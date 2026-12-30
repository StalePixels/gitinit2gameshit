#!/usr/bin/env python3
"""Makes the two files of sp_say_text.py: the words that it knows, and its letter-to-sound rules.

usage: sp_say_words.py CMUDICT LIST [LIST ...] [--out DIR]

CMUDICT is cmudict.dict from https://github.com/cmusphinx/cmudict. A LIST is a list of
words, one on each line, from 12Dicts (http://wordlist.aspell.net/12dicts/):
International/2of4brif.txt and American/6of12.txt made the files that are here.

It takes the words that are in CMUdict and in a list, and changes their American sounds into
the British symbols of the speech folder. To do that it first finds which letters of a word
make which sound: "hot" and "father" have the same vowel in CMUdict, and only the letter
tells them apart. BRITISH has the words that no general change gets right.

sp_say_words.txt has the words that sp_say_text.py does not make itself from another word and
a regular ending. sp_say_rules.txt has the rules, which are counted from all the words: what a
letter sounds like after and before some other letters. A rule is there only when it says
something else than the shorter rule.
"""
import argparse
import math
import os
import re
from collections import Counter, defaultdict

import sp_say_text
from sp_say_text import CONTEXTS, DOUBLES, is_vowel, with_ending

RULE_WORDS = 2          # how many words a rule needs
ROUNDS = 4              # of the search for the letters of each sound

NOTICE = """# From the CMU Pronouncing Dictionary, https://github.com/cmusphinx/cmudict, changed: fewer
# words, and British sounds in the symbols of the speech folder. Made by tools/sp_say_words.py.
# The words were chosen with the 12Dicts lists of Alan Beale, which are in the public domain.
#
"""

LICENCE = """
Copyright (C) 1993-2015 Carnegie Mellon University. All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
   The contents of this file are deemed to be source code.

2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in
   the documentation and/or other materials provided with the
   distribution.

This work was supported in part by funding from the Defense Advanced
Research Projects Agency, the Office of Naval Research and the National
Science Foundation of the United States of America, and by member
companies of the Carnegie Mellon Sphinx Speech Consortium. We acknowledge
the contributions of many volunteers to the expansion and improvement of
this dictionary.

THIS SOFTWARE IS PROVIDED BY CARNEGIE MELLON UNIVERSITY ``AS IS'' AND
ANY EXPRESSED OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL CARNEGIE MELLON UNIVERSITY
NOR ITS EMPLOYEES BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
"""

CONSONANTS = {
    'B': 'b', 'CH': '(ch)', 'D': 'd', 'DH': '(dth)', 'F': 'f', 'G': 'g', 'HH': 'h', 'JH': 'j', 'K': 'k', 'L': 'l',
    'M': 'm', 'N': 'n', 'NG': '(ng)', 'P': 'p', 'R': 'r', 'S': 's', 'SH': '(sh)', 'T': 't', 'TH': '(th)', 'V': 'v',
    'W': 'w', 'Y': 'y', 'Z': 'z', 'ZH': '(zh)'}
VOWELS = {'AW': '(ow)', 'AY': '(ii)', 'EH': 'e', 'EY': '(ay)', 'IH': 'i', 'IY': '(ee)', 'OW': '(oo)', 'OY': '(oy)',
          'UH': '(uh)'}

# Words with the vowel of "bath": a long (ar) where American English has a short a.
BATH = re.compile(r"""^(?:
    (?:un|over|multi)?(?:ask|task)(?:s|ed|ing|er|ers)? | (?:un)?mask(?:s|ed|ing)? | (?:b|c|fl)ask(?:s|ed|ing)? | basket.* | casket.*
  | (?:blood|foot|sun|bird)?(?:bath)(?:s|room.*|tub.*|robe.*)? | .*path(?:s|way.*|finder.*) | (?:foot|tow|war|by|bridle)?path
  | (?:be)?half.* | (?:be)?hal(?:f|ve|ves|ved|ving) | cal(?:f|ves|ving|ved) | laugh.* | draught.* | (?:over|under)draft.*
  | (?:.*[^o])?staff(?:s|ed|ing|room|er|ers)? | after.* | (?:here|there|where)after | .*craft.* | (?:re)?draft.* | raft(?:s|er|ers|ing)?
  | graft.* | shaft.* | (?:cam|crank)shaft.* | aft | daft.* | waft.*
  | (?:.*[^s])?class(?:|es|ed|ing|room.*|mate.*|y|less|work) | .*glass(?:|es|y|ware|house.*) | .*grass(?:|es|y|land.*|roots|hopper.*)
  | (?:.*[^m])?pass(?:|es|ed|ing|er|ers|able|word.*|port.*|book.*|over) | passer.* | past | past(?:or|ors|oral|ure|ures|ime|imes) | pasture.*
  | (?:.*[^b])brass(?:|es|y) | brass(?:|es|y)
  | (?:bel|break|stead|hold|color)?fast(?:|s|ed|er|est|ing|ness|en|ens|ened|ening|ener|eners|ball.*) | un?fast.*
  | (?:ever|out)?last(?:|s|ed|ing|ingly|ly) | (?:.*[a-z])?cast(?:|s|ing|ings|er|ers|away.*|e|es|ed|le|les|off.*)
  | (?:fore|main)?mast(?:|s) | .*master.* | .*blast.* | vast.* | nast(?:y|ier|iest|ily|iness) | contrast.* | aghast | ghastly
  | .*plaster.* | (?:.*[^o])?disast.* | .*alabaster.* | (?:en)?gasp.* | .*grasp.* | rasp(?:|s|ed|ing) | clasp.* | unclasp.*
  | .*plant(?:|s|ed|er|ers|ing|ings) | slant.* | (?:im|em)?grant(?:|s|ed|ing) | chant(?:|s|ed|ing|er|ers) | (?:dis)?enchant.*
  | .*vantage(?:|s|d) | cant | shant | aunt.*
  | (?:un)?answer.* | danc.* | (?:mis|per)?chanc.* | glanc.* | (?:free)?lance.* | (?:un)?advanc.* | franc(?:e|es|is|o) | pranc.* | .*tranc(?:e|es|ed|ing)
  | (?:circum)?stances? | enhanc.* | nuances? | .*branch.* | ranch.* | avalanch.* | blanch.*
  | command(?:|s|ed|er|ers|ing|ment|ments|o|os) | .*demand.* | (?:un)?reprimand.* | (?:counter)mand.*
  | .*sampl.* | (?:counter)?examples? | banana.* | giraffe.* | .*graph(?:|s|ed|ing) | moustache.* | (?:.*)rather | pajama.* | pyjama.*
  | alas | castle.* | .*castle | slander.* | flabbergast.* | bastard.*
)$""", re.VERBOSE)

# A word of BATH can have another short a: "aftermath", "grassland". It is long only before these.
BATH_NEXT = 's|th|l?[fv]|n[tcds]|ch|na|mpl|ph'
BATH_NOT = re.compile('m-th$|(?<!m)(?<!rim)(?<!^sl)-nd|-nk|tr-ns')

# What no general change gives, in symbols.
BRITISH = """
a (er)
the (dth)(er)
and and
hello he(ll)(oo)
orange orinj
oranges orinjiz
of ov
from from
what wot
whatever wotev(er)
was woz
wasn't woz(er)nt
because bikoz
to t(ou)
into int(ou)
been b(ee)n
again (er)gen
against (er)genst
says sez
live liv
lives l(ii)vz
read r(ee)d
lead l(ee)d
wind wind
winds windz
winding w(ii)ndi(ng)
wound w(ou)nd
wounds w(ou)ndz
close kl(oo)z
closer kl(oo)s(er)
use y(ouu)z
used y(ouu)zd
excuse iksky(ouu)z
house h(ow)s
record rek(or)d
records rek(or)dz
object objikt
objects objikts
project projekt
projects projekts
present prez(er)nt
presents prez(er)nts
progress pr(oo)gres
process pr(oo)ses
desert dez(er)t
deserts dez(er)ts
content kontent
contents kontents
contest kontest
contract kontrakt
contrast kontr(ar)st
conduct kondukt
conflict konflikt
convict konvikt
combat kombat
export eksp(or)t
import imp(or)t
increase i(ng)kr(ee)s
insert ins(err)t
minute minit
minutes minits
perfect p(err)fikt
permit p(err)mit
produce pr(er)dy(ou)s
rebel reb(er)l
rebels reb(er)lz
refuse rify(ouu)z
subject subjikt
suspect suspekt
transfer transf(err)
transport transp(or)t
upset upset
tear t(ear)
tears t(ear)z
bow b(oo)
row r(oo)
bass b(ay)s
dove duv
tomato t(er)m(ar)t(oo)
tomatoes t(er)m(ar)t(oo)z
vase v(ar)z
schedule (sh)edy(ou)l
scheduled (sh)edy(ou)ld
lieutenant leften(er)nt
lieutenants leften(er)nts
leisure le(zh)(er)
privacy priv(er)s(ee)
zebra zebr(er)
zebras zebr(er)z
z zed
either (ii)(dth)(er)
neither n(ii)(dth)(er)
clerk kl(ar)k
clerks kl(ar)ks
derby d(ar)b(ee)
garage garij
route r(ou)t
routes r(ou)ts
router r(ou)t(er)
figure fig(er)
figures fig(er)z
buoy b(oy)
buoys b(oy)z
herb h(err)b
herbs h(err)bz
herbal h(err)b(er)l
advertisement (er)dv(err)tism(er)nt
advertisements (er)dv(err)tism(er)nts
laboratory l(er)bor(er)tr(ee)
vitamin vit(er)min
vitamins vit(er)minz
aluminium al(ouu)mini(er)m
dynasty din(er)st(ee)
wrath ro(th)
shone (sh)on
mobile m(oo)b(ii)l
progressed pr(er)grest
ate et
bouquet b(ou)k(ay)
ballet bal(ay)
cafe kaf(ay)
depot dep(oo)
debris debr(ee)
detour d(ee)t(or)
ghoul g(ouu)l
ghouls g(ouu)lz
gauge g(ay)j
salmon sam(er)n
squirrel skwir(er)l
squirrels skwir(er)lz
syrup sir(er)p
stirrup stir(er)p
stirrups stir(er)ps
yoghurt yog(er)t
yogurt yog(er)t
zenith zeni(th)
anti ant(ee)
semi sem(ee)
multi mult(ee)
sausage sosij
sausages sosijiz
australia ostr(ay)l(ee)(er)
australian ostr(ay)l(ee)(er)n
austria ostr(ee)(er)
cauliflower kolifl(ow)(er)
laurel lor(er)l
exhausted igz(or)stid
patent p(ay)t(er)nt
pasta past(er)
mama m(er)m(ar)
papa p(er)p(ar)
yacht yot
yachts yots
sixth siks(th)
twelfth twelf(th)
borough bur(er)
thorough (th)ur(er)
thoroughly (th)ur(er)l(ee)
were w(err)
weren't w(err)nt
we're w(ear)
they're (dth)(aer)
you're y(or)
your y(or)
yours y(or)z
yourself y(or)self
our (ow)(er)
ours (ow)(er)z
their (dth)(aer)
i'm (ii)m
i've (ii)v
i'll (ii)l
i'd (ii)d
who'll h(ouu)l
could've k(uh)d(er)v
should've (sh)(uh)d(er)v
would've w(uh)d(er)v
might've m(ii)t(er)v
gonna gon(er)
wanna won(er)
gotta got(er)
gimme gim(ee)
lemme lem(ee)
dunno dun(oo)
ain't (ay)nt
'em (er)m
'til til
'cause koz
ok (oo)k(ay)
okay (oo)k(ay)
mr mist(er)
mrs misiz
ms miz
dr dokt(er)
vs v(err)s(er)s
versus v(err)s(er)s
tv t(ee)v(ee)
hp (ay)(ch)p(ee)
xp eksp(ee)
hmm hm
shh (sh)
psst pst
grr g(err)
brr b(err)
oops (ou)ps
yay y(ay)
yikes y(ii)ks
aha (ar)h(ar)
ha h(ar)
haha h(ar)h(ar)
ah (ar)
hooray h(uh)r(ay)
hurrah h(uh)r(ar)
ooh (ouu)
ow (ow)
ouch (ow)(ch)
yeah y(aer)
ew y(ouu)
percent p(er)sent
thirty (th)(err)t(ee)
putt put
putts puts
putter put(er)
putting p(uh)(tt)i(ng)
bogey b(oo)g(ee)
birdie b(err)d(ee)
joystick j(oy)stik
pixel piks(er)l
sprite spr(ii)t
respawn r(ee)sp(or)n
turbo t(err)b(oo)
ninja ninj(er)
ninjas ninj(er)z
boss bos
wizard wiz(er)d
hyper h(ii)p(er)
status st(ay)t(er)s
with wi(dth)
within wi(dth)in
without wi(dth)(ow)t
erase ir(ay)z
erased ir(ay)zd
apparent (er)par(er)nt
mega meg(er)
cyber s(ii)b(er)
robot r(oo)bot
robots r(oo)bots
combine k(er)mb(ii)n
convert k(er)nv(err)t
buffet b(uh)f(ay)
detail d(ee)t(ay)l
details d(ee)t(ay)lz
discount disk(ow)nt
essay es(ay)
escort esk(or)t
protest pr(oo)test
resume rizy(ouu)m
survey s(err)v(ay)
coyote k(oy)(oo)t(ee)
diesel d(ee)z(er)l
era (ear)r(er)
lever l(ee)v(er)
levers l(ee)v(er)z
scythe s(ii)(dth)
psalm s(ar)m
tissue ti(sh)(ou)
moped m(oo)ped
lawyer l(or)y(er)
heifer hef(er)
tsar z(ar)
plaza pl(ar)z(er)
euro y(or)r(oo)
euros y(or)r(oo)z
mature m(er)ty(or)
forbidden f(er)bid(er)n
concrete ko(ng)kr(ee)t
grenade gr(er)n(ay)d
corps k(or)
"""


def read_cmudict(path):
    """{word: its first sounds}, without the marks of where a word is from."""
    out = {}
    with open(path, encoding='utf-8') as f:
        for line in f:
            name, *sounds = line.split('#')[0].split()
            if re.fullmatch("'?[a-z]+(?:'[a-z]+)*", name):
                out[name] = sounds
    return out


def read_list(path):
    out = set()
    with open(path, encoding='latin-1') as f:
        for line in f:
            word = re.sub(r'[^a-z\']+$', '', line.strip().lower())
            if re.fullmatch("[a-z']+", word):
                out.add(word)
    return out


def american(word):
    """The American spellings that a British one can have."""
    for a, b in (('our', 'or'), ('is(e|ed|es|er|ers|ing|ation|ations)$', r'iz\1'), ('ys(e|ed|es|er|ers|ing)$', r'yz\1'),
                 ('tre(s|d)?$', r'ter\1'), ('ll(ed|ing|er|ers)$', r'l\1'), ('ence$', 'ense'), ('ogue', 'og'), ('grey', 'gray'),
                 ('ae', 'e'), ('oe', 'e'), ('mould', 'mold'), ('plough', 'plow'), ('tyre', 'tire'), ('amme', 'am'), ('cheque', 'check')):
        other = re.sub(a, b, word)
        if other != word:
            yield other


# ---------------------------------------------------------------------------
# Which letters make which sound
# ---------------------------------------------------------------------------

def align(word, sounds, chance):
    """The sounds of each letter, none to two, that are the most likely together. Or None."""
    n, m = len(word), len(sounds)
    best = [{0: (0., None)}]
    for i in range(n):
        row = {}
        for j, (score, _) in best[i].items():
            for k in range(3):
                if j + k > m or m - j - k > 2 * (n - i - 1):
                    continue
                s = score + chance(word[i], sounds[j:j + k])
                if j + k not in row or s > row[j + k][0]:
                    row[j + k] = (s, k)
        best.append(row)
    if m not in best[n]:
        return None
    out, j = [], m
    for i in range(n, 0, -1):
        k = best[i][j][1]
        out.append(tuple(sounds[j - k:j]))
        j -= k
    return out[::-1]


def bare(sounds):
    return tuple(s.rstrip('012') for s in sounds)


def first_chance(letter, sounds):
    """Before anything is counted: a vowel letter makes a vowel, and a consonant its own sound."""
    if not sounds:
        return -2.5
    score = 0. if len(sounds) == 1 else -5.
    for s in sounds:
        s = s.rstrip('012')
        if (s in CONSONANTS) == (letter in 'aeiou'):
            score -= 4
        elif s[0].lower() != letter and letter not in 'aeiouy':
            score -= 2
    return score


def align_all(words):
    """{word: the sounds of each of its letters}"""
    chance = first_chance
    for _ in range(ROUNDS):
        done = {w: align(w.replace("'", ''), s, chance) for w, s in words.items()}
        count, total = Counter(), Counter()
        for w, a in done.items():
            for letter, sounds in zip(w.replace("'", ''), a or ()):
                count[letter, bare(sounds)] += 1
                total[letter] += 1

        def chance(letter, sounds, count=count, total=total):
            return math.log((count[letter, bare(sounds)] + .01) / (total[letter] + 1))
    return {w: a for w, a in done.items() if a}


# ---------------------------------------------------------------------------
# American to British
# ---------------------------------------------------------------------------

def before_r(v, stress, head, spelled, rest):
    """The symbol of a vowel before R and another vowel. spelled: its letters. rest: the word after them."""
    if v in ('EH', 'AE', 'EY'):
        if stress == '2' and re.match(r'r(y|ies|ily)', rest):
            return '(er)'                       # military
        if spelled == 'e':
            return '(ear)' if re.match('ri[aou]', rest) else '(aer)' if re.match('re($|s$|[abfiuvw])', rest) and head else 'e'
        if spelled == 'a':
            if rest.startswith('rr') or re.match(r'r(o|a|is|it|ic|if|ish)', rest):
                return 'a'
            return '(aer)'
        return '(aer)' if len(spelled) > 1 else 'e'
    if v == 'AA':
        return 'o' if spelled == 'o' or re.search('(w|wh|qu)$', head) else '(ar)'
    if v == 'AO':
        if stress == '2' and re.match(r'r(y|ies|ily)', rest):
            return '(er)'                       # category
        if spelled == 'o' and re.match(r'r(r|i[bcdfgtzs](?!ed|es)|est|eig|ang|al(?!ar)|enc|idor|on|osc)', rest):
            return '(or)' if re.search('(^|fl|ch|p|t|ct|u)$', head) and re.match('r(al|ien)', rest) else 'o'
        return 'o' if spelled == 'a' and rest.startswith('rr') or spelled == 'o' and not head and re.match('ra[ct]', rest) else '(or)'
    if v in ('IH', 'IY'):
        if v == 'IY' and (spelled == 'y' or head == 'r'):
            return '(ee)'                       # copyright, rerun
        return 'i' if spelled in ('i', 'y') and v == 'IH' else '(ear)'
    if v == 'UH':
        return '(or)'
    return None


def british(word, letters_of):
    """The symbols of each letter of a word, from its American sounds."""
    word = word.replace("'", '')
    flat = [(i, s) for i, sounds in enumerate(letters_of) for s in sounds]
    out = [''] * len(word)
    bath = BATH.match(word)
    for k, (i, s) in enumerate(flat):
        v, stress = s.rstrip('012'), s[-1]
        after = flat[k + 1][1].rstrip('012') if k + 1 < len(flat) else None
        later = flat[k + 2][1].rstrip('012') if k + 2 < len(flat) else None
        if v == 'R':
            if after and after not in CONSONANTS:
                out[i] += 'r'
            continue
        if v in CONSONANTS:
            out[i] += CONSONANTS[v]
            continue
        # the letters of this vowel: the silent ones beside it are part of it
        a, b = i, i + 1
        while a and not letters_of[a - 1] and word[a - 1] in 'aeiou':
            a -= 1
        while b < len(word) and not letters_of[b] and word[b] in 'aeiouwyhgl' and not word.startswith('ll', b):
            b += 1
        spelled, head, rest = word[a:b], word[:a], word[b:]
        vowel_next = after is not None and after not in CONSONANTS
        if after == 'R' and v != 'AH' and v in ('AA', 'AE', 'AO', 'EH', 'EY', 'IH', 'IY', 'UH', 'UW'):
            if later and later not in CONSONANTS:
                symbol = before_r(v if v != 'UW' else 'UH', stress, head, spelled, rest)
            else:
                symbol = {'AA': '(ar)', 'AO': '(or)', 'UH': '(or)', 'UW': '(or)', 'IH': '(ear)', 'IY': '(ear)'}.get(v, '(aer)')
                if v == 'AO' and stress == '0':
                    symbol = '(er)'
            if v in ('UH', 'UW') and word[i] == 'u' and out[i] == '' and re.search('[tdn]$', head):
                symbol = 'y' + symbol
        elif v == 'ER':
            if stress != '0' and vowel_next and re.match('(u|o|ou)rr?', word[a:]) and not re.search('urring|urred', word):
                symbol = 'u'                    # hurry
            else:
                symbol = '(er)' if stress == '0' else '(err)'
            if vowel_next:
                symbol += 'r'
        elif v == 'AA':
            if spelled.startswith('o') and not spelled.startswith('ou') or spelled[:1] in 'ey':
                symbol = 'o'
            elif spelled[:2] in ('au', 'aw', 'ou') or re.match('al[ldtk]', word[a:]):
                symbol = '(or)'
            else:
                symbol = 'o' if re.search('(w|wh|qu)$', head) else '(ar)'
        elif v == 'AO':
            if re.fullmatch('o|og|oh|ow', spelled) or (re.search('(w|wh|qu)$', head) and re.match('[ns]|tch|l?l[aeio](?!d$|ng$|r$|rs$)', rest)):
                symbol = 'o'
            else:
                symbol = 'o' if 'ou' in spelled and after == 'F' else '(or)'
        elif v == 'AE':
            symbol = '(ar)' if bath and re.match(BATH_NEXT, 'f' if 'gh' in spelled else rest) and not BATH_NOT.search(head + '-' + rest) else 'a'
        elif v == 'AH':
            if stress != '0':
                symbol = 'u'
            elif i == 0 and re.match('un|up(?!on)', word):
                symbol = 'u'                    # unlock
            elif word[i] == 'a' and re.fullmatch('ge[sd]?', rest):
                symbol = 'i'                    # village
            elif word[i] in 'iy' and re.fullmatch('les?|led', rest) and head[-1:] in tuple('bdgmrstx'):
                symbol = '(ii)'                 # missile
            elif word[i] in 'iy' and not re.match('[aou]', word[i + 1:]) and after:
                symbol = 'i'
            elif word[i] == 'e' and (rest == 's' and head[-1:] in tuple('cghsxz') or re.fullmatch('ds?|sts?|dly|th|t(?![aeiouh]).*', rest)):
                symbol = 'i'
            else:
                symbol = '(er)'
        elif v == 'UW':
            symbol = '(ouu)' if stress != '0' and (after is None or after in ('B', 'D', 'G', 'V', 'Z', 'DH', 'M', 'N', 'L')) else '(ou)'
            if out[i] == '' and word[a] in 'ue' and re.search('[tdn]$', head):
                symbol = 'y' + symbol           # new
        elif v == 'IH' and word[i] == 'i' and after == 'Z' and re.match('[sz]ation', rest):
            symbol = '(ii)'
        else:
            symbol = VOWELS[v]
        out[i] += symbol
    for i in range(len(word) - 1):              # a letter that is there twice, and makes one sound
        if word[i] == word[i + 1]:
            one, more = (out[i], out[i + 1]) if out[i] else (out[i + 1], '')
            if one * 2 in DOUBLES and (not more or is_vowel(more)):
                out[i], out[i + 1] = '(%s)' % (one * 2), more
    return out


# ---------------------------------------------------------------------------
# Rules
# ---------------------------------------------------------------------------

def learn(spelled, least=RULE_WORDS):
    """{the letters around a letter, that one a capital: its symbols}, from {word: the symbols of each letter}."""
    left, right = CONTEXTS[-1]
    places = []
    for word, chunks in spelled.items():
        word = '_' * left + word.replace("'", '') + '_' * right
        places += [(word[i - left:i] + word[i].upper() + word[i + 1:i + 1 + right], c) for i, c in enumerate(chunks, left)]
    rules = {}
    now = [None] * len(places)
    for a, b in CONTEXTS:
        groups = defaultdict(list)
        for n, (key, _) in enumerate(places):
            groups[key[left - a:left + 1 + b]].append(n)
        for key, group in groups.items():
            if len(group) < least and (a, b) != (0, 0):
                continue
            count = Counter(places[n][1] for n in group)
            top = min(count, key=lambda c: (-count[c], c))
            before = now[group[0]]
            if top != before and count[top] > count[before]:
                rules[key] = top
                for n in group:
                    now[n] = top
    return rules


# ---------------------------------------------------------------------------

def spell_all(cmudict, lists):
    """{word: the symbols of each letter} of all words that are in CMUdict and in a list."""
    wanted = set().union(*(read_list(p) for p in lists))
    cmu = read_cmudict(cmudict)
    aligned = align_all({w: s for w, s in cmu.items() if w in wanted or "'" in w and not w.endswith("'s") and w[0] != "'"
                         and w.split("'")[0] in wanted})
    out = {w: british(w, a) for w, a in aligned.items()}
    # British spellings: the letters of the American one, when there are as many sounds
    for w in sorted(wanted - set(cmu)):
        for other in american(w):
            if other in cmu:
                a = align(w, cmu[other], first_chance)
                if a:
                    out[w] = british(w, a)
                break
    return out


def make(cmudict, lists):
    """(the words, the rules)"""
    spelled = spell_all(cmudict, lists)
    fixed = dict(line.split(' ') for line in BRITISH.strip().splitlines())
    rules = learn({w: s for w, s in spelled.items() if w not in fixed})
    words = {w: ''.join(s) for w, s in spelled.items()}
    words.update(fixed)
    # shorter words first: a word stays out when it is another one with an ending
    kept = {}
    for w in sorted(words, key=lambda w: (len(w), w)):
        if with_ending(w, kept.get) != words[w]:
            kept[w] = words[w]
    return kept, rules


def write(path, title, pairs):
    with open(path, 'w', encoding='ascii') as f:
        f.write('# %s\n%s' % (title, NOTICE))
        f.write(''.join('# %s\n' % line if line else '#\n' for line in LICENCE.strip().splitlines()))
        f.write(''.join('%s %s\n' % p for p in sorted(pairs.items())))


def main():
    p = argparse.ArgumentParser(description='Makes the words and the rules of sp_say_text.py.')
    p.add_argument('cmudict', metavar='CMUDICT')
    p.add_argument('lists', metavar='LIST', nargs='+')
    p.add_argument('--out', metavar='DIR', default=sp_say_text.TOOLS_DIR)
    args = p.parse_args()
    words, rules = make(args.cmudict, args.lists)
    write(os.path.join(args.out, 'sp_say_words.txt'), 'The words that sp.py say knows.', words)
    write(os.path.join(args.out, 'sp_say_rules.txt'), 'What a letter sounds like between others. _ is outside the word, - is silent.',
          {k: v or '-' for k, v in rules.items()})
    print('%d words and %d rules in %s' % (len(words), len(rules), args.out))


if __name__ == '__main__':
    main()

#ifndef ISO_PAGES_H
#define ISO_PAGES_H

/* The RAM of the isometric view. To move a part, change its number here. The
 * bank and the pages with a name are also in banks.mk: move them there too, with
 * sp.py bank remove NAME --force and sp.py bank add. */

#define ISO_BANK        19      /* 16K, iso: the code of the view and of this folder */
#define ISO_LAYER2_A    9       /* 16K, three in a row: a Layer 2 picture */
#define ISO_LAYER2_B    16      /* 16K, three in a row: the other one */
#define ISO_WORK_PAGE   24      /* 8K: the tables of the view */
#define ISO_ART_PAGE    25      /* 8K, isoart: the ground, and the colours of the movers */
#define ISO_MAP_PAGE    26      /* 8K, isomap: the blocks of the map */
#define THINGS_PAGE     27      /* 8K, things */
#define BUILDINGS_PAGE  28      /* 8K, buildings */
#define PIPER_PAGE      29      /* 8K, piper */
#define BEASTS_PAGE     30      /* 8K, beasts: haggis, Nessie, notes and midges */
#define HILLS_PAGE      40      /* 8K each, hills_a to hills_d */

#endif

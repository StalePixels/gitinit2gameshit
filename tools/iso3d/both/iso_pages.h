#ifndef ISO_PAGES_H
#define ISO_PAGES_H

/* The RAM of the isometric view. To move a part, change its number here. The
 * bank and the last two pages are also in banks.mk: move them there too, with
 * sp.py bank remove NAME --force and sp.py bank add. */

#define ISO_BANK        {bank}      /* 16K, iso: the code of the view and of this folder */
#define ISO_LAYER2_A    {layer2_a}       /* 16K, three in a row: a Layer 2 picture */
#define ISO_LAYER2_B    {layer2_b}      /* 16K, three in a row: the other one */
#define ISO_WORK_PAGE   {work}      /* 8K: the tables of the view */
#define ISO_ART_PAGE    {art}      /* 8K, isoart: the pixels of the pictures */
#define ISO_MAP_PAGE    {map}      /* 8K, isomap: the blocks of the map */

#endif

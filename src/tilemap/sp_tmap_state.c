#include "tilemap/tilemap.h"

/* The tilemap state that sp_tmap_setup writes and the map functions read.
 * It is in its own file so that the program can link it in main memory and
 * sp_tmap_setup, which runs once, in a bank. */
sp_tmap_t sp_tmap_state;

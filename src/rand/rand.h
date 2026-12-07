/*
 * rand: routines that use random numbers.
 *
 * No function here changes an MMU slot or calls another library function.
 * The shuffles call z88dk's rand(), which z88dk links in main memory
 * unless the program moves its library.
 */

#ifndef SP_RAND_H
#define SP_RAND_H

#include <stdint.h>

/*
 * sp_shuffle_u8: put n bytes into random order with the Fisher-Yates
 * shuffle, the same as sp_shuffle_fisher_yates_u8. Uses z88dk's rand();
 * seed it with srand() first, or every run gives the same order. The index
 * is rand() % (i + 1), so the orders are only as even as rand() and that
 * modulo allow.
 *   buf: the bytes.
 *   n:   number of bytes, 0 to 255. 0 and 1 leave buf as it is.
 * Changes: rand()'s state. MMU: none.
 * Calls: none.
 */
void sp_shuffle_u8(uint8_t *buf, uint8_t n);

/*
 * sp_shuffle_fisher_yates_u8: the same shuffle as sp_shuffle_u8, where
 * the algorithm can give any order of the n bytes.
 *   buf: the bytes.
 *   n:   number of bytes, 0 to 255. 0 and 1 leave buf as it is.
 * Changes: rand()'s state. MMU: none.
 * Calls: none.
 */
void sp_shuffle_fisher_yates_u8(uint8_t *buf, uint8_t n);

/*
 * sp_shuffle_sattolo_u8: put n bytes into a random order with Sattolo's
 * algorithm. From the last place down to the second, each place swaps with
 * a place chosen from the places before it, never with itself, so every
 * byte ends in a place other than its own: the result is one cycle through
 * all n places. Uses z88dk's rand(); seed it with srand() first. The index
 * is rand() % i for place i.
 *   buf: the bytes.
 *   n:   number of bytes, 0 to 255. 0 and 1 leave buf as it is.
 * Changes: rand()'s state. MMU: none.
 * Calls: none.
 */
void sp_shuffle_sattolo_u8(uint8_t *buf, uint8_t n);

#endif

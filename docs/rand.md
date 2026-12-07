# rand

Routines that use random numbers.

```c
#include "rand/rand.h"
```

Compile with `-I` set to this repo's `src/` folder.

No function in this folder changes an MMU slot or calls another library function. The shuffles call z88dk's `rand()`, which z88dk links in main memory unless the program moves its library.

The folder has two shuffles. They make the same number of `rand()` calls and differ in the places they can choose:

- Fisher-Yates (`sp_shuffle_fisher_yates_u8`, and `sp_shuffle_u8`, a separate copy of the same function under its first name): the algorithm can give any order of the bytes.
- Sattolo's algorithm (`sp_shuffle_sattolo_u8`): every byte moves away from its place, and the result is one cycle through all the places. Orders in which a byte stays in its place never come out.

## sp_shuffle_u8

```c
void sp_shuffle_u8(uint8_t *buf, uint8_t n);
```

Puts `n` bytes into random order with the Fisher-Yates shuffle, the same as `sp_shuffle_fisher_yates_u8`: from the last place down to the second, each place swaps with a place chosen from itself and the places before it. It uses z88dk's `rand()`. Seed it with `srand()` first, or every run gives the same order. The index is `rand() % (i + 1)`, so the orders are only as even as `rand()` and that modulo allow.

**Arguments**
- `buf`: the bytes.
- `n`: number of bytes, 0 to 255. 0 and 1 leave `buf` as it is.

**Returns** nothing.

**Changes** the state of `rand()`. No MMU slot.

**Calls** none.

**Since** `0.1.0`

## sp_shuffle_fisher_yates_u8

```c
void sp_shuffle_fisher_yates_u8(uint8_t *buf, uint8_t n);
```

The same shuffle as `sp_shuffle_u8`, under the algorithm's name. For the same `rand()` sequence both give the same order.

**Arguments**
- `buf`: the bytes.
- `n`: number of bytes, 0 to 255. 0 and 1 leave `buf` as it is.

**Returns** nothing.

**Changes** the state of `rand()`. No MMU slot.

**Calls** none.

**Since** `0.1.0`

## sp_shuffle_sattolo_u8

```c
void sp_shuffle_sattolo_u8(uint8_t *buf, uint8_t n);
```

Puts `n` bytes into random order with Sattolo's algorithm: from the last place down to the second, each place swaps with a place chosen from the places before it, never with itself. Every byte therefore ends in a place other than its own, and the order is one cycle through all `n` places. It uses z88dk's `rand()`. Seed it with `srand()` first, or every run gives the same order. The index for place `i` is `rand() % i`, so the orders are only as even as `rand()` and that modulo allow.

**Arguments**
- `buf`: the bytes.
- `n`: number of bytes, 0 to 255. 0 and 1 leave `buf` as it is.

**Returns** nothing.

**Changes** the state of `rand()`. No MMU slot.

**Calls** none.

**Since** `0.1.0`

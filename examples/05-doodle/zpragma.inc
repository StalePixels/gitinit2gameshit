// Main memory is 0x8000 up to the stack; banks run at 0xC000.
// The Makefile's --main-fence (0xBBD8) keeps 1K for the stack.
#pragma output REGISTER_SP = 0xBFD8
#pragma output CLIB_EXIT_STACK_SIZE = 1
// sp.py sets DOTN_LAST_PAGE in banks.mk (SP_PRAGMAS).

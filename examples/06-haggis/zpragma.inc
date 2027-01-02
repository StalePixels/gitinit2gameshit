// The stack is at the top of main memory, below the banks at 0xC000.
#pragma output REGISTER_SP = 0xBFE0
#pragma output CLIB_MALLOC_HEAP_SIZE = 0
#pragma output CLIB_STDIO_HEAP_SIZE = 0
#pragma output CLIB_EXIT_STACK_SIZE = 1
// The banks run at 0xC000.
#pragma output CRT_ORG_BANK_19 = 0xC000
#pragma output CRT_ORG_BANK_22 = 0xC000
#pragma output CRT_ORG_BANK_23 = 0xC000

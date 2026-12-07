#include "df/df.h"

/* The request and the reader's configuration, in main memory. ready is 0
 * at start, so every call fails until sp_df_open or sp_df_open_at
 * succeeds. */
sp_df_req_t sp_df_req;

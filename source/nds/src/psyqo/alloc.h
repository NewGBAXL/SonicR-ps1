/* the PlayStation program's allocator names (psyqo) on the DS: the C library's heap */
#pragma once
#include <stdlib.h>
#define psyqo_malloc malloc
#define psyqo_free free
#define psyqo_realloc realloc

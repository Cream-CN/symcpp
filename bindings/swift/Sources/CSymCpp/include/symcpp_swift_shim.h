#ifndef SYMCPP_SWIFT_SHIM_H
#define SYMCPP_SWIFT_SHIM_H

#include <stdlib.h>

/* Re-export the repository public C ABI header for SwiftPM's C target. */
#include "../../../../../include/symcpp/symcpp.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Release only the malloc'd array shell; element handles are owned by Swift. */
static inline void symcpp_swift_expr_array_free_shell(sym_expr_t** items) {
    free(items);
}

#ifdef __cplusplus
}
#endif

#endif /* SYMCPP_SWIFT_SHIM_H */

// Weak native stubs for the JsDbHostSys extern symbols
// (host_db_request / host_is_web, declared in jsdb.blood).
//
// On wasm32 this file is empty: host_db_request stays
// undefined at link time (--allow-undefined via the web
// linker wrapper) and is satisfied by the JS host
// (blooder web/worker.js createJsDb); host_is_web likewise
// becomes a JS import returning 1.
//
// Natively the stubs fail every request and report
// is_web = 0, so concord's own tests link standalone.
// Weak so an app linking a strong host implementation (the
// blooder web host's native stub log) wins without a
// duplicate-symbol error.
#ifndef __wasm32__

#include <stddef.h>
#include <stdint.h>

__attribute__((weak)) int64_t host_db_request(int32_t db, const uint8_t *req,
                                              size_t req_len, uint8_t *out,
                                              size_t out_cap) {
    (void)db;
    (void)req;
    (void)req_len;
    (void)out;
    (void)out_cap;
    return -1;
}

__attribute__((weak)) int32_t host_is_web(void) {
    return 0;
}

#endif /* __wasm32__ */

//#include <debug.h>
//#include "qp_lib.h"
#include "Tbl.h"
#include <stdlib.h>
#include <string.h>

struct qp_ctx {
    Tbl *root;
};

void qp_init(void **trie_out) {
    struct qp_ctx *ctx;

    if (!trie_out) return;
    ctx = (struct qp_ctx *)malloc(sizeof(*ctx));
    if (ctx) {
        ctx->root = 0;
    }
    *trie_out = ctx;
}

int qp_post(void *trie, const char *key, unsigned klen, const void *payload) {
    struct qp_ctx *ctx = (struct qp_ctx *)trie;
    char *owned;
    Tbl *next_root;

//    if (!ctx || !key || !payload) return -1;

    /* New key: allocate owned copy */
    owned = (char *)malloc(klen + 1);
    if (!owned) return -1;
    memcpy(owned, key, klen + 1);

    next_root = Tsetl(ctx->root, owned, klen, (void *)payload);
    if (!next_root) {
        free(owned);
        return -1;
    }

    ctx->root = next_root;
    return 0;
}

int qp_find(void *trie, const char *key, unsigned klen, const void **payload_out) {
    struct qp_ctx *ctx = (struct qp_ctx *)trie;
    void *val;

    val = Tgetl(ctx->root, key, klen);
    if (!val) return 0;

    *payload_out = val;
    return 1;
}

int qp_delete(void *trie, const char *key, unsigned klen) {
    struct qp_ctx *ctx = (struct qp_ctx *)trie;
    const char *owned = 0;
    void *val = 0;

    ctx->root = Tdelkv(ctx->root, key, klen, &owned, &val);
    if (!owned) return -1;

    free((void *)owned);
    return 0;
}

void qp_fini(void **trie_ptr) {
    struct qp_ctx *ctx;
    const char *g = 0, *k = 0;
    size_t j = 0, l = 0;

    if (!trie_ptr || !*trie_ptr) return;
    ctx = (struct qp_ctx *)(*trie_ptr);

    while (ctx->root) {
        void *v = 0;

        if (!Tnextl(ctx->root, &k, &l, &v)) {
            break;
        }
	if (g) {
	    ctx->root = Tdell(ctx->root, g, j);
	    free((void *)g);
	}
	g = k;
	j = l;
    }
    if (g) {
	ctx->root = Tdell(ctx->root, g, j);
	free((void *)g);
    }

    free(ctx);
    *trie_ptr = 0;
}

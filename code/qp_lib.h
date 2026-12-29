#ifndef QP_LIB_H
#define QP_LIB_H

void qp_init(void **trie_out);
int  qp_post(void *trie, const char *key, unsigned klen, const void *payload);
int  qp_find(void *trie, const char *key, unsigned klen, const void **payload_out);
int  qp_delete(void *trie, const char *key, unsigned klen);
void qp_fini(void **trie_ptr);

#endif

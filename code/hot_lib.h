#ifndef HOT_C_H
#define HOT_C_H

#ifdef __cplusplus
extern "C" {
#endif

void hot_init(void **trie_out);
int  hot_post(void *trie, const char *key, const void *payload);
int  hot_find(void *trie, const char *key, const void **payload_out);
int  hot_delete(void *trie, const char *key);
void hot_fini(void **trie_ptr);

#ifdef __cplusplus
}
#endif

#endif

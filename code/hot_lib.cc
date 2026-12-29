#include "hot_lib.h"
#include <cstdlib>
#include <cstring>
#include <hot/singlethreaded/HOTSingleThreaded.hpp>

namespace {

struct Entry {
    const void *payload;
};

template <typename T>
struct EntryKeyExtractor {
    using KeyType = const char *;
    inline KeyType operator()(T const &entry) const {
        return (KeyType) (entry + 1);
    }
};

using Trie = hot::singlethreaded::HOTSingleThreaded<Entry *, EntryKeyExtractor>;

Entry *make_entry(const char *key, const void *payload) {
    unsigned p = strlen(key) + 1;
    auto *e = static_cast<Entry *>(std::malloc(sizeof(Entry) + p));
    if (!e) return nullptr;
    memcpy((void *) (e + 1), key, p);
    e->payload = payload;
    return e;
}

void free_entry(Entry *e) {
    if (e) {
        std::free(e);
    }
}

} // namespace

extern "C" {

void hot_init(void **trie_out) {
    if (!trie_out) return;
    *trie_out = new Trie();
}

int hot_post(void *trie, const char *key, const void *payload) {
    auto *t = static_cast<Trie *>(trie);

    Entry *e = make_entry(key, payload);
    if (!e) return 1;

    if (!t->insert(e)) {
        free_entry(e);
	return 1;
    }
    return 0;
}

int hot_find(void *trie, const char *key, const void **payload_out) {
    auto *t = static_cast<Trie *>(trie);

    auto res = t->lookup(key);
    if (!res.mIsValid) return 0;

    if (payload_out) {
        *payload_out = res.mValue->payload;
    }
    return 1;
}

int hot_delete(void *trie, const char *key) {
    auto *t = static_cast<Trie *>(trie);

    auto res = t->lookup(key);
    if (!res.mIsValid) return 1;

    Entry *target = res.mValue;
    t->remove(key);
    free_entry(target);
    return 0;
}

void hot_fini(void **trie_ptr) {
    if (!trie_ptr || !*trie_ptr) return;
    auto *t = static_cast<Trie *>(*trie_ptr);

    //unsigned j = 0;
    for (auto it = t->begin(); it != t->end(); ++it) {
        free_entry(*it);
	//j++;
    }
    delete t;
    //fprintf(stderr, "freed %d entries.\n", j);
    *trie_ptr = nullptr;
}

} // extern "C"


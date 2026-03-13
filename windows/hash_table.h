#ifndef HASH_TABLE_H
#define HASH_TABLE_H

#define TABLE_SIZE 10007
#define MAX_KEY 256

typedef struct HashNode {
    char key[MAX_KEY];
    int count;
    struct HashNode *next;
} HashNode;

typedef struct {
    HashNode *table[TABLE_SIZE];
} HashTable;

void init_table(HashTable *ht);
void insert(HashTable *ht, const char *key);
int get_count(HashTable *ht, const char *key);
void find_max(HashTable *ht, char *key, int *count);

#endif
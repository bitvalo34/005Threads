#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hash_table.h"

unsigned int hash(const char *key) {
    unsigned int h = 0;

    while(*key) {
        h = (h * 31) + *key++;
    }

    return h % TABLE_SIZE;
}

void init_table(HashTable *ht) {
    for(int i = 0; i < TABLE_SIZE; i++) {
        ht->table[i] = NULL;
    }
}

void insert(HashTable *ht, const char *key) {
    unsigned int index = hash(key);

    HashNode *node = ht->table[index];

    while(node) {
        if(strcmp(node->key, key) == 0) {
            node->count++;
            return;
        }
        node = node->next;
    }

    HashNode *new_node = malloc(sizeof(HashNode));
    strcpy(new_node->key, key);
    new_node->count = 1;
    new_node->next = ht->table[index];

    ht->table[index] = new_node;
}

int get_count(HashTable *ht, const char *key) {
    unsigned int index = hash(key);

    HashNode *node = ht->table[index];

    while(node) {
        if(strcmp(node->key, key) == 0) {
            return node->count;
        }

        node = node->next;
    }

    return 0;
}

void find_max(HashTable *ht, char *key, int *count) {
    *count = 0;

    for(int i = 0; i < TABLE_SIZE; i++) {
        HashNode *node = ht->table[i];

        while(node) {
            if(node->count > *count) {
                *count = node->count;
                strcpy(key, node->key);
            }

            node = node->next;
        }
    }
}
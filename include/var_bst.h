#ifndef GENERIC_BST_H
#define GENERIC_BST_H

#include <stdbool.h>

// an "interesting" semi-generic impl of a binary tree.
// I made a separate module from runtime.c for encapsulation...
// and made it generic to avoid circular dependecies.

#define BST_ELEMENT void *

typedef void (*varbintree_freef)( BST_ELEMENT el );
typedef int (*varbintree_compf)( const char *key, BST_ELEMENT el );
typedef const char *(*varbintree_keyf)( BST_ELEMENT el );

typedef struct varbintree *varbintree;

typedef struct {
  varbintree tree;
  varbintree_freef fef;
  varbintree_compf cmpf;
  varbintree_keyf keyf;
} bintreeroot;

extern void free_bintree( bintreeroot node );
extern BST_ELEMENT bintree_find( bintreeroot v, const char *key );
extern bool bintree_set( bintreeroot *v, BST_ELEMENT el );

#endif

#include "../include/var_bst.h"

#include <assert.h>
#include <stdlib.h>

// We could have implemented a generic binary tree here - Davin

// storing variables as key-value pairs in binary tree improves fetching efficiency
struct varbintree {
    BST_ELEMENT var;
    varbintree left;
    varbintree right;
};

// freeing bintree structure helper.
static void free_inner(varbintree node, varbintree_freef fef) {
    if (node == NULL) return;
    free_inner(node->left, fef);
    free_inner(node->right, fef);
    (*fef)(node->var);
    free(node->var);
    free(node);
}

void free_bintree(bintreeroot root) {
    free_inner(root.tree, root.fef);
}

// because this is the only function where I used a while loop,
// it's also the only one that doesn't need an internal wrapper function for the bintree.
BST_ELEMENT bintree_find(bintreeroot root, const char *key) {
    varbintree v = root.tree;
    while (v != NULL) {
        int compare = (*root.cmpf)(key, v->var);
        if (compare == 0) {
            return v->var;
        } else if (compare < 0) {
            v = v->left;
        } else {
            v = v->right;
        }
    }
    return NULL;
}

static varbintree set_inner(varbintree v, BST_ELEMENT rtvar, bintreeroot *root, bool *success) {
    const char *key = (*root->keyf)(rtvar);

    if (v == NULL) {
        varbintree node = malloc(sizeof(struct varbintree));
        if (node == NULL) {
            *success = false;
            return NULL;
        }
        node->var = rtvar;
        node->left = NULL;
        node->right = NULL;
        return node;
    }

    int compare = (*root->cmpf)(key, v->var);
    if (compare == 0) {
        (*root->fef)(v->var);
        free(v->var);
        v->var = rtvar;
        return v;
    } else if (compare < 0) {
        v->left = set_inner(v->left, rtvar, root, success);
        return v;
    } else {
        v->right = set_inner(v->right, rtvar, root, success);
        return v;
    }
}

bool bintree_set(bintreeroot *root, BST_ELEMENT rtvar) {
    assert(root != NULL);
    assert(rtvar != NULL);

    bool success = true;
    root->tree = set_inner(root->tree, rtvar, root, &success);
    return success;
}

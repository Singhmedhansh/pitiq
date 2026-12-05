#include "pitiq/dsa/traversal.h"

#include "pitiq/dsa/simple_queue.h"

#include <stddef.h>

typedef struct VisitList {
    int32_t    *ids;
    int32_t     capacity;
    int32_t     count;
    OpCounters *counters;
} VisitList;

static void visit(VisitList *list, int32_t id)
{
    if (list->counters != NULL) {
        list->counters->node_visits++;
    }
    if (list->count < list->capacity) {
        list->ids[list->count] = id;
    }
    list->count++;
}

/* @lab:begin bst_recursive_traversals */
static void bst_preorder(const BstNode *node, VisitList *list)
{
    if (node == NULL) {
        return;
    }
    visit(list, node->id);                   /* node first */
    bst_preorder(node->left, list);
    bst_preorder(node->right, list);
}

static void bst_inorder(const BstNode *node, VisitList *list)
{
    if (node == NULL) {
        return;
    }
    bst_inorder(node->left, list);
    visit(list, node->id);                   /* node between its subtrees: sorted */
    bst_inorder(node->right, list);
}

static void bst_postorder(const BstNode *node, VisitList *list)
{
    if (node == NULL) {
        return;
    }
    bst_postorder(node->left, list);
    bst_postorder(node->right, list);
    visit(list, node->id);                   /* node last */
}
/* @lab:end */

/* @lab:begin bst_levelorder */
static int32_t bst_levelorder(const BstNode *root, VisitList *list, int32_t node_count)
{
    SimpleQueue queue;
    if (root == NULL) {
        return 0;
    }
    if (!simple_queue_create(&queue, node_count)) {
        return -1;
    }
    QueueItem item = queue_item_value(0, 0);
    item.bst_node = (BstNode *)root;
    simple_queue_enqueue(&queue, item);      /* start with the root */
    while (simple_queue_dequeue(&queue, &item)) {
        const BstNode *node = item.bst_node;
        visit(list, node->id);               /* visit in the order nodes were queued */
        if (node->left != NULL) {
            item.bst_node = node->left;
            simple_queue_enqueue(&queue, item);   /* children wait behind this row */
        }
        if (node->right != NULL) {
            item.bst_node = node->right;
            simple_queue_enqueue(&queue, item);
        }
    }
    simple_queue_destroy(&queue);
    return 0;
}
/* @lab:end */

int32_t bst_traverse(const Bst *tree, TraversalOrder order, int32_t *out_ids, int32_t capacity, OpCounters *counters)
{
    VisitList list = {out_ids, capacity, 0, counters};
    switch (order) {
    case TRAVERSAL_PREORDER:  bst_preorder(tree->root, &list); break;
    case TRAVERSAL_INORDER:   bst_inorder(tree->root, &list); break;
    case TRAVERSAL_POSTORDER: bst_postorder(tree->root, &list); break;
    case TRAVERSAL_LEVELORDER:
        if (bst_levelorder(tree->root, &list, tree->size) < 0) {
            return -1;
        }
        break;
    }
    return list.count < capacity ? list.count : capacity;
}

static void avl_recursive(const AvlNode *node, TraversalOrder order, VisitList *list)
{
    if (node == NULL) {
        return;
    }
    if (order == TRAVERSAL_PREORDER) {
        visit(list, node->id);
    }
    avl_recursive(node->left, order, list);
    if (order == TRAVERSAL_INORDER) {
        visit(list, node->id);
    }
    avl_recursive(node->right, order, list);
    if (order == TRAVERSAL_POSTORDER) {
        visit(list, node->id);
    }
}

int32_t avl_traverse(const Avl *tree, TraversalOrder order, int32_t *out_ids, int32_t capacity, OpCounters *counters)
{
    VisitList list = {out_ids, capacity, 0, counters};
    if (order != TRAVERSAL_LEVELORDER) {
        avl_recursive(tree->root, order, &list);
    } else if (tree->root != NULL) {
        SimpleQueue queue;
        if (!simple_queue_create(&queue, tree->size)) {
            return -1;
        }
        QueueItem item = queue_item_value(0, 0);
        item.avl_node = tree->root;
        simple_queue_enqueue(&queue, item);
        while (simple_queue_dequeue(&queue, &item)) {
            const AvlNode *node = item.avl_node;
            visit(&list, node->id);
            if (node->left != NULL) {
                item.avl_node = node->left;
                simple_queue_enqueue(&queue, item);
            }
            if (node->right != NULL) {
                item.avl_node = node->right;
                simple_queue_enqueue(&queue, item);
            }
        }
        simple_queue_destroy(&queue);
    }
    return list.count < capacity ? list.count : capacity;
}

/* @lab:begin nary_traversals */
static void nary_recursive(const NaryNode *node, TraversalOrder order, VisitList *list)
{
    if (node == NULL) {
        return;
    }
    if (order != TRAVERSAL_POSTORDER) {
        visit(list, node->id);               /* pre-order: parent before children */
    }
    for (const NaryNode *child = node->first_child; child != NULL; child = child->next_sibling) {
        nary_recursive(child, order, list);  /* every child, left to right */
    }
    if (order == TRAVERSAL_POSTORDER) {
        visit(list, node->id);               /* post-order: parent after children */
    }
}
/* @lab:end */

int32_t nary_traverse(const NaryTree *tree, TraversalOrder order, int32_t *out_ids, int32_t capacity, OpCounters *counters)
{
    VisitList list = {out_ids, capacity, 0, counters};
    if (order != TRAVERSAL_LEVELORDER) {
        nary_recursive(tree->root, order, &list);
    } else if (tree->root != NULL) {
        SimpleQueue queue;
        if (!simple_queue_create(&queue, tree->size)) {
            return -1;
        }
        QueueItem item = queue_item_value(0, 0);
        item.nary_node = tree->root;
        simple_queue_enqueue(&queue, item);
        while (simple_queue_dequeue(&queue, &item)) {
            const NaryNode *node = item.nary_node;
            visit(&list, node->id);
            for (NaryNode *child = node->first_child; child != NULL; child = child->next_sibling) {
                item.nary_node = child;
                simple_queue_enqueue(&queue, item);
            }
        }
        simple_queue_destroy(&queue);
    }
    return list.count < capacity ? list.count : capacity;
}

const char *traversal_order_name(TraversalOrder order)
{
    switch (order) {
    case TRAVERSAL_PREORDER:   return "preorder";
    case TRAVERSAL_INORDER:    return "inorder";
    case TRAVERSAL_POSTORDER:  return "postorder";
    case TRAVERSAL_LEVELORDER: return "levelorder";
    default:                   return "unknown";
    }
}

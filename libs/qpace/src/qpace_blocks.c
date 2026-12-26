
#include "qpace_blocks.h"

// cape includes
#include <sys/cape_log.h>
#include <stc/cape_map.h>
#include <stc/cape_list.h>

//-----------------------------------------------------------------------------

struct QPaceBlocksElement_s
{
    QPaceBlocksBlock block;
    CapeListNode node;
    
    // Reference to the key owned by the context map.
    const CapeString data_key;
};

//-----------------------------------------------------------------------------

struct QPaceBlocksBlock_s
{
    // Does not own the elements.
    CapeList elements;

    // Reference to the sorted block list.
    CapeList blocks;
    CapeListNode node;

    void* block_user_ptr;
    fct_qpace_blocks__on_block_event on_block_event;
    
    void* element_user_ptr;
    fct_qpace_blocks__on_element_event on_element_event;

    void* block_data;
};

//-----------------------------------------------------------------------------

static int __STDCALL qpace_blocks__block_compare (void* ptr1, void* ptr2)
{
    QPaceBlocksBlock block1 = ptr1;
    QPaceBlocksBlock block2 = ptr2;

    number_t size1 = cape_list_size (block1->elements);
    number_t size2 = cape_list_size (block2->elements);

    if (size1 < size2)
    {
        return -1;
    }

    if (size1 > size2)
    {
        return 1;
    }

    return 0;
}

//-----------------------------------------------------------------------------

static QPaceBlocksBlock qpace_blocks_block_new (void* block_user_ptr, fct_qpace_blocks__on_block_event on_block_event, void* element_user_ptr, fct_qpace_blocks__on_element_event on_element_event)
{
    QPaceBlocksBlock self = CAPE_NEW (struct QPaceBlocksBlock_s);

    self->elements = cape_list_new (NULL);

    self->blocks = NULL;
    self->node = NULL;

    self->block_user_ptr = block_user_ptr;
    self->on_block_event = on_block_event;
    
    self->element_user_ptr = element_user_ptr;
    self->on_element_event = on_element_event;

    if (self->on_block_event)
    {
        self->block_data = self->on_block_event (self, self->block_user_ptr, QPACE_EVENT_ADD, NULL);
    }
    else
    {
        self->block_data = NULL;
    }

    return self;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_block_del (QPaceBlocksBlock* p_self)
{
    if (*p_self)
    {
        QPaceBlocksBlock self = *p_self;

        if (self->on_block_event)
        {
            self->on_block_event (self, self->block_user_ptr, QPACE_EVENT_REMOVE, self->block_data);
        }

        cape_list_del (&(self->elements));

        CAPE_DEL (p_self, struct QPaceBlocksBlock_s);
    }
}

//-----------------------------------------------------------------------------

static number_t qpace_blocks_block_size (QPaceBlocksBlock self)
{
    return cape_list_size (self->elements);
}

//-----------------------------------------------------------------------------

static void qpace_blocks_block_reposition (QPaceBlocksBlock self)
{
    if (self->blocks && self->node)
    {
        cape_list_node_reposition (self->blocks, self->node, qpace_blocks__block_compare);
    }
}

//-----------------------------------------------------------------------------

static void qpace_blocks_block_add_element (QPaceBlocksBlock self, QPaceBlocksElement element)
{
    element->block = self;
    element->node = cape_list_push_back (self->elements, element);

    qpace_blocks_block_reposition (self);
}

//-----------------------------------------------------------------------------

static void qpace_blocks_block_rm_element (QPaceBlocksBlock self, QPaceBlocksElement element)
{
    if (element->node)
    {
        cape_list_node_extract (self->elements, element->node);

        element->node = NULL;
        element->block = NULL;

        qpace_blocks_block_reposition (self);
    }
}

//-----------------------------------------------------------------------------

static int qpace_blocks_block_move_element (QPaceBlocksBlock self, CapeListNode node, QPaceBlocksBlock target)
{
    QPaceBlocksElement element;

    if (self == target || NULL == node)
    {
        return FALSE;
    }

    element = cape_list_node_data (node);

    // Remove the element from the source block.
    cape_list_node_extract (self->elements, node);

    element->node = NULL;
    element->block = NULL;

    // Update the source block position.
    qpace_blocks_block_reposition (self);

    // Add the element to the target block.
    qpace_blocks_block_add_element (target, element);

    // Notify about the element move.
    if (self->on_element_event)
    {
        self->on_element_event (self, target, self->element_user_ptr, QPACE_EVENT_MOVE, element->data_key);
    }

    return TRUE;
}

//-----------------------------------------------------------------------------

static int qpace_blocks_block_evacuate (QPaceBlocksBlock self, CapeList other_blocks, number_t max_elements)
{
    if (0 == cape_list_size (self->elements))
    {
        return TRUE;
    }

    while (cape_list_size (self->elements) > 0)
    {
        CapeListNode target_node = cape_list_front (other_blocks);

        if (NULL == target_node)
        {
            return FALSE;
        }

        QPaceBlocksBlock target = cape_list_node_data (target_node);

        // All remaining blocks are full.
        if (qpace_blocks_block_size (target) >= max_elements)
        {
            return FALSE;
        }

        // Move one element from the source block.
        CapeListNode element_node = cape_list_back (self->elements);

        if (!qpace_blocks_block_move_element (self, element_node, target))
        {
            return FALSE;
        }
    }

    return TRUE;
}

//-----------------------------------------------------------------------------

static number_t qpace_blocks_block__move_elements (QPaceBlocksBlock source, QPaceBlocksBlock target, number_t count)
{
    number_t moved = 0;

    while (moved < count)
    {
        CapeListNode node = cape_list_back (source->elements);

        if (!node)
        {
            break;
        }

        QPaceBlocksElement element = cape_list_node_data (node);

        cape_list_node_extract (source->elements, node);

        element->block = target;
        element->node = cape_list_push_back (target->elements, element);

        moved++;

        // Notify about the element move.
        if (source->on_element_event)
        {
            source->on_element_event (source, target, source->element_user_ptr, QPACE_EVENT_MOVE, element->data_key);
        }
    }

    if (moved)
    {
        qpace_blocks_block_reposition (source);
        qpace_blocks_block_reposition (target);
    }

    return moved;
}

//-----------------------------------------------------------------------------

static QPaceBlocksElement qpace_blocks_element_new (QPaceBlocksBlock block, const CapeString data_key)
{
    QPaceBlocksElement self = CAPE_NEW (struct QPaceBlocksElement_s);

    self->block = NULL;
    self->node = NULL;
    
    self->data_key = data_key;

    qpace_blocks_block_add_element (block, self);

    return self;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_element_del (QPaceBlocksElement* p_self)
{
    if (*p_self)
    {
        QPaceBlocksElement self = *p_self;

        if (self->block)
        {
            qpace_blocks_block_rm_element (self->block, self);
        }

        CAPE_DEL (p_self, struct QPaceBlocksElement_s);
    }
}

//-----------------------------------------------------------------------------

static void __STDCALL qpace_blocks_context__blocks__on_del (void* ptr)
{
    QPaceBlocksBlock h = ptr;

    h->node = NULL;
    h->blocks = NULL;

    qpace_blocks_block_del (&h);
}

//-----------------------------------------------------------------------------

static void __STDCALL qpace_blocks_context__elements__on_del (void* key, void* val)
{
    {
        CapeString h = key;
        cape_str_del (&h);
    }

    {
        QPaceBlocksElement h = val;
        qpace_blocks_element_del (&h);
    }
}

//-----------------------------------------------------------------------------

struct QPaceBlocksContext_s
{
    QPace qpace;

    CapeMap elements;
    CapeList blocks;

    number_t max_elements;

    void* context_user_ptr;
    fct_qpace_blocks__on_context_event on_context_event;
    fct_qpace_blocks__on_element_event on_element_event;

    void* block_user_ptr;
    fct_qpace_blocks__on_block_event on_block_event;

    void* context_data;

}; typedef struct QPaceBlocksContext_s* QPaceBlocksContext;

//-----------------------------------------------------------------------------

static QPaceBlocksContext qpace_blocks_context_new (QPace qpace, number_t max_elements, void* context_user_ptr, fct_qpace_blocks__on_context_event on_context_event, void* block_user_ptr, fct_qpace_blocks__on_block_event on_block_event, fct_qpace_blocks__on_element_event on_element_event)
{
    QPaceBlocksContext self = CAPE_NEW (struct QPaceBlocksContext_s);

    self->qpace = qpace;

    self->elements = cape_map_new (cape_map__compare__s, qpace_blocks_context__elements__on_del, NULL);
    self->blocks = cape_list_new (qpace_blocks_context__blocks__on_del);

    self->max_elements = max_elements;

    self->context_user_ptr = context_user_ptr;
    self->on_context_event = on_context_event;
    self->on_element_event = on_element_event;

    self->block_user_ptr = block_user_ptr;
    self->on_block_event = on_block_event;

    if (self->on_context_event)
    {
        self->context_data = self->on_context_event (self->context_user_ptr, QPACE_EVENT_ADD, NULL);
    }
    else
    {
        self->context_data = NULL;
    }

    return self;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_context_del (QPaceBlocksContext* p_self)
{
    if (*p_self)
    {
        QPaceBlocksContext self = *p_self;

        if (self->on_context_event)
        {
            self->context_data = self->on_context_event (self->context_user_ptr, QPACE_EVENT_REMOVE, self->context_data);
        }

        // Elements are removed before their blocks.
        cape_map_del (&(self->elements));
        cape_list_del (&(self->blocks));

        CAPE_DEL (p_self, struct QPaceBlocksContext_s);
    }
}

//-----------------------------------------------------------------------------

static QPaceBlocksBlock qpace_blocks_context__extract_smallest_block (QPaceBlocksContext self)
{
    CapeListNode node = cape_list_front (self->blocks);

    if (node)
    {
        QPaceBlocksBlock block = cape_list_node_data (node);

        cape_list_node_extract (self->blocks, node);

        block->node = NULL;
        block->blocks = NULL;

        return block;
    }

    return NULL;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_context__compact (QPaceBlocksContext self)
{
    number_t element_count;
    number_t block_count;
    number_t required_blocks;

    if (0 == self->max_elements)
    {
        return;
    }

    element_count = cape_map_size (self->elements);
    block_count = cape_list_size (self->blocks);

    required_blocks = element_count / self->max_elements;

    if (element_count % self->max_elements)
    {
        required_blocks++;
    }

    while (block_count > required_blocks)
    {
        int res;

        // The smallest block is the best candidate for removal.
        QPaceBlocksBlock source = qpace_blocks_context__extract_smallest_block (self);

        if (NULL == source)
        {
            cape_log_msg (CAPE_LL_WARN, "QPACE", "blocks", "can't extract smallest block");
            break;
        }

        // Move its elements into the remaining blocks.
        res = qpace_blocks_block_evacuate (source, self->blocks, self->max_elements);

        if (FALSE == res)
        {
            cape_log_msg (CAPE_LL_WARN, "QPACE", "blocks", "block can't be evacuated");

            // Restore the source block in sorted order.
            source->blocks = self->blocks;
            source->node = cape_list_insert (self->blocks, source, qpace_blocks__block_compare);

            break;
        }

        // The source block is now empty.
        qpace_blocks_block_del (&source);

        block_count--;
    }
}

//-----------------------------------------------------------------------------

static void qpace_blocks_context__rebalance (QPaceBlocksContext self)
{
    if (!self || !self->blocks || 0 == self->max_elements)
    {
        return;
    }

    qpace_blocks_context__compact (self);

    while (TRUE)
    {
        CapeListNode n_target = cape_list_front (self->blocks);
        CapeListNode n_source = cape_list_back (self->blocks);

        QPaceBlocksBlock target;
        QPaceBlocksBlock source;

        number_t min_size;
        number_t max_size;
        number_t move_count;
        number_t available;

        // The list can become empty after compacting.
        if (!n_target || !n_source || n_target == n_source)
        {
            break;
        }

        target = cape_list_node_data (n_target);
        source = cape_list_node_data (n_source);

        if (!target || !source)
        {
            break;
        }

        min_size = qpace_blocks_block_size (target);
        max_size = qpace_blocks_block_size (source);

        if (max_size <= min_size + 1)
        {
            break;
        }

        move_count = (max_size - min_size) / 2;

        available = self->max_elements - min_size;

        if (move_count > available)
        {
            move_count = available;
        }

        if (0 == move_count)
        {
            break;
        }

        if (qpace_blocks_block__move_elements (source, target, move_count) != move_count)
        {
            break;
        }
    }
}

//-----------------------------------------------------------------------------

static QPaceBlocksBlock qpace_blocks_context__find_block (QPaceBlocksContext self, int* created)
{
    CapeListNode node;
    QPaceBlocksBlock result;

    *created = FALSE;

    if (0 == self->max_elements)
    {
        return NULL;
    }

    // The block list is sorted by size.
    node = cape_list_front (self->blocks);

    if (node)
    {
        result = cape_list_node_data (node);

        if (qpace_blocks_block_size (result) < self->max_elements)
        {
            return result;
        }
    }

    // All existing blocks are full. Create a new block.
    result = qpace_blocks_block_new (self->block_user_ptr, self->on_block_event, self->context_user_ptr, self->on_element_event);

    result->blocks = self->blocks;
    result->node = cape_list_insert (self->blocks, result, qpace_blocks__block_compare);

    *created = TRUE;

    return result;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_context_add (QPaceBlocksContext self, const CapeString data_key)
{
    CapeMapNode n = cape_map_find (self->elements, (void*)data_key);

    if (n)
    {
        cape_log_msg (CAPE_LL_WARN, "QPACE", "blocks", "cannot add element: double key found");
    }
    else
    {
        int created;

        QPaceBlocksBlock block = qpace_blocks_context__find_block (self, &created);

        if (block)
        {
            CapeString key_copy = cape_str_cp (data_key);
            QPaceBlocksElement element = qpace_blocks_element_new (block, key_copy);

            // The map owns the key and the element.
            cape_map_insert (self->elements, (void*)key_copy, (void*)element);

            if (created)
            {
                qpace_blocks_context__rebalance (self);
            }
        }
        else
        {
            cape_log_msg (CAPE_LL_WARN, "QPACE", "blocks", "cannot add element: no free block was found");
        }
    }
}

//-----------------------------------------------------------------------------

static void qpace_blocks_context_rm (QPaceBlocksContext self, const CapeString data_key)
{
    CapeMapNode n = cape_map_find (self->elements, (void*)data_key);

    if (NULL == n)
    {
        cape_log_fmt (CAPE_LL_WARN, "QPACE", "blocks", "cannot remove element: key (%s) not found", data_key);
    }
    else
    {
        cape_map_erase (self->elements, n);

        qpace_blocks_context__rebalance (self);
    }
}

//-----------------------------------------------------------------------------

struct QPaceBlocksSchedulerContext_s
{
    QPaceBlocks blocks;
    QPaceBlocksBlock block;
    void* block_data;

}; typedef struct QPaceBlocksSchedulerContext_s* QPaceBlocksSchedulerContext;

//-----------------------------------------------------------------------------

static QPaceBlocksSchedulerContext qpace_blocks_scheduler_context_new (QPaceBlocks blocks, QPaceBlocksBlock block)
{
    QPaceBlocksSchedulerContext self = CAPE_NEW (struct QPaceBlocksSchedulerContext_s);

    self->blocks = blocks;
    self->block = block;
    self->block_data = NULL;

    return self;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_scheduler_context_del (QPaceBlocksSchedulerContext* p_self)
{
    if (*p_self)
    {
        CAPE_DEL (p_self, struct QPaceBlocksSchedulerContext_s);
    }
}

//-----------------------------------------------------------------------------

struct QPaceBlocks_s
{
    QPace qpace;
    CapeMap contexts;

    number_t max_elements;
    number_t window_ms;

    void* user_ptr;
    fct_qpace_blocks__on_context_event on_context_event;
    fct_qpace_blocks__on_block_event on_block_event;
    fct_qpace_blocks__on_element_event on_element_event;
};

//-----------------------------------------------------------------------------

static void __STDCALL qpace_blocks__contexts__on_del (void* key, void* val)
{
    {
        CapeString h = key;
        cape_str_del (&h);
    }

    {
        QPaceBlocksContext h = val;
        qpace_blocks_context_del (&h);
    }
}

//-----------------------------------------------------------------------------

QPaceBlocks qpace_blocks_new (QPace qpace, number_t max_elements, number_t window_ms)
{
    QPaceBlocks self = CAPE_NEW (struct QPaceBlocks_s);

    self->qpace = qpace;
    self->contexts = cape_map_new (cape_map__compare__s, qpace_blocks__contexts__on_del, NULL);

    self->max_elements = max_elements;
    self->window_ms = window_ms;

    self->user_ptr = NULL;
    self->on_context_event = NULL;
    self->on_block_event = NULL;
    self->on_element_event = NULL;

    return self;
}

//-----------------------------------------------------------------------------

void qpace_blocks_del (QPaceBlocks* p_self)
{
    if (*p_self)
    {
        QPaceBlocks self = *p_self;

        cape_map_del (&(self->contexts));

        CAPE_DEL (p_self, struct QPaceBlocks_s);
    }
}

//-----------------------------------------------------------------------------

static int __STDCALL qpace_blocks__on_pace_event (void* user_ptr, QPaceItem qpace_item, QPACE_EVENT type)
{
    QPaceBlocksSchedulerContext scheduler_context = user_ptr;

    switch (type)
    {
        case QPACE_EVENT_EVENT:
        {
            QPaceBlocks self = scheduler_context->blocks;

            if (self->on_block_event)
            {
                self->on_block_event (scheduler_context->block, self->user_ptr, QPACE_EVENT_EVENT, scheduler_context->block_data);
            }

            break;
        }
        default:
        {
            break;
        }
    }

    return TRUE;
}

//-----------------------------------------------------------------------------

static void* __STDCALL qpace_blocks__on_block_event (QPaceBlocksBlock block, void* user_ptr, QPACE_EVENT type, void* data)
{
    QPaceBlocks self = user_ptr;

    switch (type)
    {
        case QPACE_EVENT_ADD:
        {
            QPaceBlocksSchedulerContext scheduler_context = qpace_blocks_scheduler_context_new (self, block);

            if (self->on_block_event)
            {
                scheduler_context->block_data = self->on_block_event (block, self->user_ptr, QPACE_EVENT_ADD, NULL);
            }

            return qpace_add (self->qpace, self->window_ms, scheduler_context, qpace_blocks__on_pace_event);
        }

        case QPACE_EVENT_REMOVE:
        {
            QPaceItem qpace_item = (QPaceItem)data;
            QPaceBlocksSchedulerContext scheduler_context = qpace_item_user_ptr (qpace_item);

            qpace_rm (self->qpace, qpace_item);

            if (self->on_block_event)
            {
                self->on_block_event (block, self->user_ptr, QPACE_EVENT_REMOVE, scheduler_context->block_data);
            }

            qpace_blocks_scheduler_context_del (&scheduler_context);

            return NULL;
        }

        case QPACE_EVENT_EVENT:
        {
            return NULL;
        }

        default:
        {
            return NULL;
        }
    }
}

//-----------------------------------------------------------------------------

void qpace_blocks_cb (QPaceBlocks self, void* user_ptr, fct_qpace_blocks__on_context_event on_context_event, fct_qpace_blocks__on_block_event on_block_event, fct_qpace_blocks__on_element_event on_element_event)
{
    self->user_ptr = user_ptr;

    self->on_context_event = on_context_event;
    self->on_block_event = on_block_event;
    self->on_element_event = on_element_event;
}

//-----------------------------------------------------------------------------

void qpace_blocks_add (QPaceBlocks self, const CapeString context_key, const CapeString data_key)
{
    CapeMapNode n = cape_map_find (self->contexts, (void*)context_key);

    QPaceBlocksContext context;

    if (n)
    {
        context = cape_map_node_value (n);
    }
    else
    {
        if (self->qpace)
        {
            // Use the internal callbacks for QPace integration.
            context = qpace_blocks_context_new (self->qpace, self->max_elements, self->user_ptr, self->on_context_event, self, qpace_blocks__on_block_event, self->on_element_event);
        }
        else
        {
            // Use the user-provided callbacks.
            context = qpace_blocks_context_new (self->qpace, self->max_elements, self->user_ptr, self->on_context_event, self->user_ptr, self->on_block_event, self->on_element_event);
        }

        cape_map_insert (self->contexts, (void*)cape_str_cp (context_key), (void*)context);
    }

    qpace_blocks_context_add (context, data_key);
}

//-----------------------------------------------------------------------------

void qpace_blocks_rm (QPaceBlocks self, const CapeString context_key, const CapeString data_key)
{
    CapeMapNode n = cape_map_find (self->contexts, (void*)context_key);

    QPaceBlocksContext context;

    if (n)
    {
        context = cape_map_node_value (n);
    }
    else
    {
        cape_log_msg (CAPE_LL_WARN, "QPACE", "blocks", "context was not found");
        return;
    }

    qpace_blocks_context_rm (context, data_key);
}

//-----------------------------------------------------------------------------


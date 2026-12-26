#include "qpace_blocks.h"

// cape includes
#include <sys/cape_log.h>
#include <stc/cape_map.h>
#include <stc/cape_list.h>

//-----------------------------------------------------------------------------

struct QPaceBlocksElement_s
{
    QPaceBlocksBlock block;
    
};

//-----------------------------------------------------------------------------

struct QPaceBlocksBlock_s
{
    // is not holding the elements
    CapeList elements;

    void* user_ptr;
    fct_qpace_blocks__on_block_event on_block_event;
    
    void* block_data;
};

//-----------------------------------------------------------------------------

static QPaceBlocksBlock qpace_blocks_block_new (void* user_ptr, fct_qpace_blocks__on_block_event on_block_event)
{
    QPaceBlocksBlock self = CAPE_NEW (struct QPaceBlocksBlock_s);
        
    self->elements = cape_list_new (NULL);
    
    self->user_ptr = user_ptr;
    self->on_block_event = on_block_event;
    
    if (self->on_block_event)
    {
        self->block_data = self->on_block_event (self, self->user_ptr, QPACE_EVENT_ADD, NULL);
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
            self->on_block_event (self, self->user_ptr, QPACE_EVENT_REMOVE, self->block_data);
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

static void qpace_blocks_block_add_element (QPaceBlocksBlock self, QPaceBlocksElement element)
{
    cape_list_push_back (self->elements, element);
    element->block = self;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_block_rm_element (QPaceBlocksBlock self, QPaceBlocksElement element)
{
    CapeListNode n = cape_list_find_first (self->elements, (void*)element);
    
    if (n)
    {
        cape_list_node_erase (self->elements, n);
    }
}

//-----------------------------------------------------------------------------

static int qpace_blocks_block_move_element (QPaceBlocksBlock self, CapeListNode n, QPaceBlocksBlock target)
{
    if (self == target)
    {
        return FALSE;
    }

    {
        QPaceBlocksElement element_to_move = cape_list_node_extract (self->elements, n);
        
        qpace_blocks_block_add_element (target, element_to_move);
    }
    
    return TRUE;
}

//-----------------------------------------------------------------------------

static int qpace_blocks_block_evacuate (QPaceBlocksBlock self, CapeList other_blocks)
{
    QPaceBlocksBlock last_next = NULL;
    
    if (0 == cape_list_size (self->elements))
    {
        return TRUE;
    }
    
    while (TRUE)
    {
        {
            QPaceBlocksBlock next = cape_list_pop_front (other_blocks);

            if (NULL == next)
            {
                next = last_next;
            }

            if (NULL == next)
            {
                return FALSE;
            }

            last_next = next;
        }

        {
            QPaceBlocksElement element_to_move = cape_list_pop_back (self->elements);

            if (NULL == element_to_move)
            {
                return TRUE;
            }

            qpace_blocks_block_add_element (last_next, element_to_move);
        }
    }
}

//-----------------------------------------------------------------------------

static QPaceBlocksElement qpace_blocks_element_new (QPaceBlocksBlock block)
{
    QPaceBlocksElement self = CAPE_NEW (struct QPaceBlocksElement_s);
        
    self->block = block;

    // assign the element to the block and assign the element's block
    qpace_blocks_block_add_element (self->block, self);

    return self;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_element_del (QPaceBlocksElement* p_self)
{
    if (*p_self)
    {
        QPaceBlocksElement self = *p_self;
        
        qpace_blocks_block_rm_element (self->block, self);
        
        CAPE_DEL (p_self, struct QPaceBlocksElement_s);
    }
}

//-----------------------------------------------------------------------------

static void __STDCALL qpace_blocks_context__blocks__on_del (void* ptr)
{
    QPaceBlocksBlock h = ptr; qpace_blocks_block_del (&h);
}

//-----------------------------------------------------------------------------

static void __STDCALL qpace_blocks_context__elements__on_del (void* key, void* val)
{
    {
        CapeString h = key; cape_str_del (&h);
    }
    {
        QPaceBlocksElement h = val; qpace_blocks_element_del (&h);
    }
}

//-----------------------------------------------------------------------------

struct QPaceBlocksContext_s
{
    QPace qpace;         // reference
    
    CapeMap elements;
    CapeList blocks;
    
    number_t max_elements;
    
    void* context_user_ptr;
    fct_qpace_blocks__on_context_event on_context_event;
    
    void* block_user_ptr;
    fct_qpace_blocks__on_block_event on_block_event;
    
    void* context_data;
    
}; typedef struct QPaceBlocksContext_s* QPaceBlocksContext;

//-----------------------------------------------------------------------------

static QPaceBlocksContext qpace_blocks_context_new (QPace qpace, number_t max_elements, void* context_user_ptr, fct_qpace_blocks__on_context_event on_context_event, void* block_user_ptr, fct_qpace_blocks__on_block_event on_block_event)
{
    QPaceBlocksContext self = CAPE_NEW (struct QPaceBlocksContext_s);
        
    self->qpace = qpace;
    
    self->elements = cape_map_new (cape_map__compare__s, qpace_blocks_context__elements__on_del, NULL);
    self->blocks = cape_list_new (qpace_blocks_context__blocks__on_del);

    self->max_elements = max_elements;
    
    self->context_user_ptr = context_user_ptr;
    self->on_context_event = on_context_event;
    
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

        cape_map_del (&(self->elements));
        cape_list_del (&(self->blocks));
        
        CAPE_DEL (p_self, struct QPaceBlocksContext_s);
    }
}

//-----------------------------------------------------------------------------

static CapeList qpace_blocks_context__create_smallest_block_list (QPaceBlocksContext self, number_t max_length)
{
    CapeList ret = cape_list_new (NULL);

    number_t block_count = cape_list_size (self->blocks);

    if ((0 == block_count) || (0 == max_length) || (0 == self->max_elements))
    {
        return ret;
    }

    number_t i;

    for (i = 0; i < max_length; i++)
    {
        QPaceBlocksBlock target = NULL;
        number_t min_size = 0;

        CapeListCursor* cursor = cape_list_cursor_new (self->blocks, CAPE_DIRECTION_FORW);

        while (cape_list_cursor_next (cursor))
        {
            QPaceBlocksBlock block = cape_list_node_data (cursor->node);

            // Start with the actual block size.
            number_t virtual_size = qpace_blocks_block_size (block);

            // Include assignments already planned for this block.
            if (cape_list_size (ret) > 0)
            {
                CapeListCursor* assigned_cursor = cape_list_cursor_new (ret, CAPE_DIRECTION_FORW);

                while (cape_list_cursor_next (assigned_cursor))
                {
                    if (block == cape_list_node_data (assigned_cursor->node))
                    {
                        virtual_size++;
                    }
                }

                cape_list_cursor_del (&assigned_cursor);
            }

            // Ignore blocks that have reached their maximum capacity.
            if (virtual_size >= self->max_elements)
            {
                continue;
            }

            // Select the currently smallest block.
            if ((NULL == target) || (virtual_size < min_size))
            {
                target = block;
                min_size = virtual_size;
            }
        }

        cape_list_cursor_del (&cursor);

        // No destination has enough capacity.
        if (NULL == target)
        {
            // Return an empty list instead of a partial assignment.
            // Otherwise evacuate() could reuse last_next and overflow a block.
            cape_list_del (&ret);
            return cape_list_new (NULL);
        }

        cape_list_push_back (ret, target);
    }

    return ret;
}

//-----------------------------------------------------------------------------

static QPaceBlocksBlock qpace_blocks_context__extract_smallest_block (QPaceBlocksContext self)
{
    QPaceBlocksBlock ret = NULL;
    
    number_t min_block_size = 0;
    CapeListNode node_to_extract = NULL;
    
    // local opbjects
    CapeListCursor* cursor = cape_list_cursor_new (self->blocks, CAPE_DIRECTION_FORW);

    while (cape_list_cursor_next (cursor))
    {
        QPaceBlocksBlock block = cape_list_node_data (cursor->node);

        number_t size = qpace_blocks_block_size (block);

        if (NULL == node_to_extract || size < min_block_size)
        {
            min_block_size = size;
            node_to_extract = cursor->node;
        }
    }

    cape_list_cursor_del (&cursor);
    
    if (node_to_extract)
    {
        ret = cape_list_node_extract (self->blocks, node_to_extract);
    }

    return ret;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_context__compact (QPaceBlocksContext self)
{
    number_t element_count = cape_map_size (self->elements);
    number_t block_count;

    number_t required_blocks = element_count / self->max_elements;

    if (element_count % self->max_elements)
    {
        required_blocks++;
    }

    for (block_count = cape_list_size (self->blocks); block_count > required_blocks; block_count--)
    {
        int res;
        CapeList evacuation_list;
        
        // Select the smallest block as source.
        QPaceBlocksBlock source = qpace_blocks_context__extract_smallest_block (self);

        if (NULL == source)
        {
            cape_log_msg (CAPE_LL_WARN, "QPACE", "blocks", "can't extract smallest block");

            break;
        }
        
        evacuation_list = qpace_blocks_context__create_smallest_block_list (self, qpace_blocks_block_size (source));
        
        // Move all elements from source to the remaining blocks.
        res = qpace_blocks_block_evacuate (source, evacuation_list);
        
        cape_list_del (&evacuation_list);
        
        if (FALSE == res)
        {
            cape_log_msg (CAPE_LL_WARN, "QPACE", "blocks", "block can't be evacuate");
            
            // re-add the block and log an error
            cape_list_push_back (self->blocks, (void*)source);
            
            break;
        }

        // remove the now empty block.
        qpace_blocks_block_del (&source);
    }
}

//-----------------------------------------------------------------------------

static void qpace_blocks_context__rebalance (QPaceBlocksContext self)
{
    qpace_blocks_context__compact (self);
    
    while (TRUE)
    {
        QPaceBlocksBlock source = NULL;
        QPaceBlocksBlock target = NULL;

        number_t source_size = 0;
        number_t target_size = 0;

        {
            CapeListCursor* cursor = cape_list_cursor_new (self->blocks, CAPE_DIRECTION_FORW);

            // Find the most and least populated blocks.
            while (cape_list_cursor_next (cursor))
            {
                QPaceBlocksBlock block = cape_list_node_data (cursor->node);

                number_t size = qpace_blocks_block_size (block);

                if (NULL == source || size > source_size)
                {
                    source = block;
                    source_size = size;
                }

                if (NULL == target || size < target_size)
                {
                    target = block;
                    target_size = size;
                }
            }

            cape_list_cursor_del (&cursor);
        }

        // Nothing to balance.
        if (NULL == source || NULL == target || source == target)
        {
            return;
        }

        // Distribution is already balanced.
        if (source_size - target_size <= 1)
        {
            return;
        }

        if (target_size >= self->max_elements)
        {
            return;
        }
        
        // Find an element in the source block.
        {
            CapeListNode element_node = cape_list_node_front (source->elements);

            if (NULL == element_node)
            {
                return;
            }

            // Move one element to the target block.
            if (!qpace_blocks_block_move_element (source, element_node, target))
            {
                return;
            }
        }
    }
}

//-----------------------------------------------------------------------------

static QPaceBlocksBlock qpace_blocks_context__find_block (QPaceBlocksContext self)
{
    QPaceBlocksBlock result = NULL;

    CapeListCursor* cursor = cape_list_cursor_new (self->blocks, CAPE_DIRECTION_FORW);

    number_t max_avaiable_block_count = 0;
    
    while (cape_list_cursor_next (cursor))
    {
        number_t block_size;
        number_t available_block_count;

        QPaceBlocksBlock block = cape_list_node_data (cursor->node);

        block_size = qpace_blocks_block_size (block);

        if (block_size >= self->max_elements)
        {
            continue;
        }

        available_block_count = self->max_elements - block_size;
        
        if (0 >= available_block_count)
        {
            // don't consider already full filled blocks
            continue;
        }

        if (available_block_count > max_avaiable_block_count)
        {
            max_avaiable_block_count = available_block_count;
            result = block;
        }
    }
    
    cape_list_cursor_del (&cursor);

    if (NULL == result)
    {
        // create a new block
        result = qpace_blocks_block_new (self->block_user_ptr, self->on_block_event);
        
        // transfer ownershipment to blocks
        cape_list_push_back (self->blocks, (void*)result);
    }
    
    return result;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_context_add (QPaceBlocksContext self, const CapeString data_key)
{
    CapeMapNode n = cape_map_find (self->elements, (void*)data_key);
    
    if (n)
    {
        // double entry
        cape_log_msg (CAPE_LL_WARN, "QPACE", "blocks", "cannot add element: double key found");
    }
    else
    {
        // check in which block the data might be going?
        QPaceBlocksBlock block = qpace_blocks_context__find_block (self);
        
        if (block)
        {
            QPaceBlocksElement element = qpace_blocks_element_new (block);
            
            // the map ownes all elements
            cape_map_insert (self->elements, (void*)cape_str_cp (data_key), (void*)element);
                        
            // start a rebalance
            qpace_blocks_context__rebalance (self);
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
        // double entry
        cape_log_fmt (CAPE_LL_WARN, "QPACE", "blocks", "cannot remove element: key (%s) not found", data_key);
    }
    else
    {
        cape_map_erase (self->elements, n);
        
        // start a rebalance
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
    QPace qpace;         // reference
    CapeMap contexts;
    
    number_t max_elements;;
    
    void* user_ptr;
    fct_qpace_blocks__on_context_event on_context_event;
    fct_qpace_blocks__on_block_event on_block_event;
};

//-----------------------------------------------------------------------------

static void __STDCALL qpace_blocks__contexts__on_del (void* key, void* val)
{
    {
        CapeString h = key; cape_str_del (&h);
    }
    {
        QPaceBlocksContext h = val; qpace_blocks_context_del (&h);
    }
}

//-----------------------------------------------------------------------------

QPaceBlocks qpace_blocks_new (QPace qpace, number_t max_elements)
{
    QPaceBlocks self = CAPE_NEW (struct QPaceBlocks_s);
        
    self->qpace = qpace;
    self->contexts = cape_map_new (cape_map__compare__s, qpace_blocks__contexts__on_del, NULL);
    
    self->max_elements = max_elements;
    
    self->user_ptr = NULL;
    self->on_context_event = NULL;
    self->on_block_event = NULL;
    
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
        case QPACE_EVENT_ADD:
        {
            // not used
            break;
        }
        case QPACE_EVENT_REMOVE:
        {
            // not sure how to handle this
            break;
        }
        case QPACE_EVENT_EVENT:
        {
            QPaceBlocks self = scheduler_context->blocks;
            
            if (self->on_block_event)
            {
                self->on_block_event (scheduler_context->block, self->user_ptr, QPACE_EVENT_EVENT, scheduler_context->block_data);
            }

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
            // create a new context
            QPaceBlocksSchedulerContext scheduler_context = qpace_blocks_scheduler_context_new (self, block);
            
            if (self->on_block_event)
            {
                scheduler_context->block_data = self->on_block_event (block, self->user_ptr, QPACE_EVENT_ADD, NULL);
            }
            
            // return a new QPaceItem as data pointer and assign the additional context
            return qpace_add (self->qpace, 10, scheduler_context, qpace_blocks__on_pace_event);
        }
        case QPACE_EVENT_REMOVE:
        {
            // convert data pointer into QPaceItem
            QPaceItem qpace_item = (QPaceItem)data;
            
            // fetch the related context
            QPaceBlocksSchedulerContext scheduler_context = qpace_item_user_ptr (qpace_item);
            
            qpace_rm (self->qpace, (QPaceItem)data);

            if (self->on_block_event)
            {
                self->on_block_event (block, self->user_ptr, QPACE_EVENT_REMOVE, scheduler_context->block_data);
            }
            
            // release the context
            qpace_blocks_scheduler_context_del (&scheduler_context);
            
            return NULL;
        }
        case QPACE_EVENT_EVENT:
        {
            // not used
            return NULL;
        }
        default:
        {
            return NULL;
        }
    }
}

//-----------------------------------------------------------------------------

void qpace_blocks_cb (QPaceBlocks self, void* user_ptr, fct_qpace_blocks__on_context_event on_context_event, fct_qpace_blocks__on_block_event on_block_event)
{
    self->user_ptr = user_ptr;
    
    self->on_context_event = on_context_event;
    self->on_block_event = on_block_event;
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
            // use the internal callbacks to handle qpace integration
            context = qpace_blocks_context_new (self->qpace, self->max_elements, self->user_ptr, self->on_context_event, self, qpace_blocks__on_block_event);
        }
        else
        {
            // use the user given callbacks
            context = qpace_blocks_context_new (self->qpace, self->max_elements, self->user_ptr, self->on_context_event, self->user_ptr, self->on_block_event);
        }

        // add a new entry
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

#include "qpace_item.h"

// cape includes
#include <sys/cape_time.h>

//-----------------------------------------------------------------------------

struct QPaceItem_s
{
    number_t window_ms;

    number_t weight;
    number_t current_weight;
    
    void* user_ptr;
    fct_qpace__on_event fct;
};

//-----------------------------------------------------------------------------

QPaceItem qpace_item_new ()
{
    QPaceItem self = CAPE_NEW (struct QPaceItem_s);
        
    self->window_ms = 0;
    
    self->weight = 0;
    self->current_weight = 0;

    self->user_ptr = NULL;
    self->fct = NULL;
    
    return self;
}

//-----------------------------------------------------------------------------

void qpace_item_del (QPaceItem* p_self)
{
    if (*p_self)
    {
        QPaceItem self = *p_self;
        
        if (self->fct)
        {
            self->fct (self->user_ptr, self, QPACE_EVENT_REMOVE);
        }
        
        CAPE_DEL (p_self, struct QPaceItem_s);
    }
}

//-----------------------------------------------------------------------------

void* qpace_item_user_ptr (QPaceItem self)
{
    return self->user_ptr;
}

//-----------------------------------------------------------------------------

void qpace_item_cb (QPaceItem self, void* user_ptr, fct_qpace__on_event fct)
{
    self->user_ptr = user_ptr;
    self->fct = fct;
}

//-----------------------------------------------------------------------------

void qpace_item_event (QPaceItem self)
{
    if (self->fct)
    {
        self->fct (self->user_ptr, self, QPACE_EVENT_EVENT);
    }
}

//-----------------------------------------------------------------------------

number_t qpace_item_schedule (QPaceItem self, number_t scale)
{
    self->current_weight = 0;
    
    if (self->window_ms <= 0)
    {
        self->weight = 0;
        return self->weight;
    }
    
    self->weight = scale / (uint64_t) self->window_ms;
    
    if (self->weight == 0)
    {
        self->weight = 1;
    }
    
    return self->weight;
}

//-----------------------------------------------------------------------------

int qpace_item_select (QPaceItem self, number_t* p_max_weight)
{
    if (self->weight == 0)
    {
        return FALSE;
    }

    self->current_weight += (int64_t) self->weight;

    if (self->current_weight > *p_max_weight)
    {
        *p_max_weight = self->current_weight;
        return TRUE;
    }

    return FALSE;
}

//-----------------------------------------------------------------------------

void qpace_item_selected (QPaceItem self, number_t total_weight)
{
    self->current_weight -= (int64_t) total_weight;
}

//-----------------------------------------------------------------------------

void qpace_item_set (QPaceItem self, number_t window_ms)
{
    self->window_ms = window_ms;
}

//-----------------------------------------------------------------------------

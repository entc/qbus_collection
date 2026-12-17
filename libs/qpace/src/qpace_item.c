#include "qpace_item.h"

// cape includes
#include <sys/cape_time.h>

//-----------------------------------------------------------------------------

struct QPaceItem_s
{
    number_t window_ms;
    
    number_t last_sent_ms;
    number_t deadline_ms;
    
    void* user_ptr;
    fct_qpace__on_event fct;
};

//-----------------------------------------------------------------------------

QPaceItem qpace_item_new ()
{
    QPaceItem self = CAPE_NEW (struct QPaceItem_s);
        
    self->window_ms = 0;
    self->last_sent_ms = 0;
    self->deadline_ms = 0;
    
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

void qpace_item_set (QPaceItem self, number_t window_ms)
{
    uint64_t current_time = cape_time_msec ();

    self->window_ms = window_ms;
    
    self->last_sent_ms = current_time;
    self->deadline_ms = current_time + window_ms;
}

//-----------------------------------------------------------------------------

void qpace_item_event (QPaceItem self, uint64_t current_time)
{
    self->last_sent_ms = current_time;
    self->deadline_ms = current_time + self->window_ms;

    if (self->fct)
    {
        self->fct (self->user_ptr, self, QPACE_EVENT_SEND);
    }
}

//-----------------------------------------------------------------------------

int qpace_item_is_next (QPaceItem self, uint64_t* p_selected_time)
{
    if (self->deadline_ms < *p_selected_time)
    {
        *p_selected_time = self->deadline_ms;
        
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

//-----------------------------------------------------------------------------

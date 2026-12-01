#include "qpace.h"

// cape includes
#include <sys/cape_thread.h>
#include <sys/cape_mutex.h>
#include <sys/cape_time.h>
#include <stc/cape_list.h>

//-----------------------------------------------------------------------------

struct QPace_s
{
    CapeList items;
    
    CapeThread thread;
    CapeMutex mutex;
    
    int running;
};

//-----------------------------------------------------------------------------

static void __STDCALL qpace__items_on_del (void* ptr)
{
    QPaceItem item = ptr; qpace_item_del (&item);
}

//-----------------------------------------------------------------------------

QPace qpace_new ()
{
    QPace self = CAPE_NEW (struct QPace_s);
    
    self->thread = cape_thread_new ();
    self->mutex = cape_mutex_new ();
        
    self->running = FALSE;
    
    self->items = cape_list_new (qpace__items_on_del);
    
    return self;
}

//-----------------------------------------------------------------------------

void qpace_del (QPace* p_self)
{
    if (*p_self)
    {
        QPace self = *p_self;
        
        qpace_stop (self);
        
        cape_list_del (&self->items);
        cape_mutex_del (&self->mutex);
        cape_thread_del (&self->thread);
        
        CAPE_DEL (p_self, struct QPace_s);
    }
}

//-----------------------------------------------------------------------------

static QPaceItem qpace__select_item (QPace self, uint64_t current_time, number_t* p_interval)
{
    QPaceItem selected = NULL;
    uint64_t selected_time = UINT64_MAX;

    cape_mutex_lock (self->mutex);

    {
        CapeListCursor* cursor = cape_list_cursor_new (self->items, CAPE_DIRECTION_FORW);
        
        while (cape_list_cursor_next (cursor))
        {
            QPaceItem item = cape_list_node_data (cursor->node);

            if (qpace_item_is_next (item, &selected_time))
            {
                selected = item;
            }
        }
        
        cape_list_cursor_del (&cursor);
    }
    
    cape_mutex_unlock (self->mutex);

    if (selected)
    {
        *p_interval = selected_time > current_time ? selected_time - current_time : 0;
    }
    else
    {
        *p_interval = 100;
    }

    return selected;
}

//-----------------------------------------------------------------------------

static int __STDCALL qpace__worker (void* ptr)
{
    QPace self = ptr;
    
    number_t interval;
    
    // returns milliseconds from monotone clock
    uint64_t current_time = cape_time_msec ();
    
    QPaceItem item = qpace__select_item (self, current_time, &interval);

    if (item)
    {
        if (interval > 0)
        {
            // wait in milliseconds
            cape_thread_sleep (interval);
        }
        
        if (!self->running)
        {
            return FALSE;
        }
        
        current_time = cape_time_msec();

        item = qpace__select_item (self, current_time, &interval);
        
        if (item && interval <= 0)
        {
            qpace_item_event (item, current_time);
        }
    }
    else
    {
        cape_thread_sleep (100);
    }
    
    return self->running;
}

//-----------------------------------------------------------------------------

void qpace_start_d (QPace self)
{
    if (FALSE == self->running)
    {
        self->running = TRUE;
        
        // start the thread
        cape_thread_start (self->thread, qpace__worker, self);
    }
}

//-----------------------------------------------------------------------------

void qpace_stop (QPace self)
{
    if (TRUE == self->running)
    {
        self->running = FALSE;
        
        // wait for thread to terminate
        cape_thread_join (self->thread);
    }
}

//-----------------------------------------------------------------------------

QPaceItem qpace_add (QPace self, number_t window_ms, void* user_ptr, fct_qpace__on_event fct)
{
    QPaceItem item = qpace_item_new ();
    
    qpace_item_cb (item, user_ptr, fct);
    
    qpace_item_set (item, window_ms);

    cape_mutex_lock (self->mutex);
    
    cape_list_push_back (self->items, (void*)item);

    cape_mutex_unlock (self->mutex);

    return item;
}

//-----------------------------------------------------------------------------

void qpace_rm (QPace self, QPaceItem item)
{
    
}

//-----------------------------------------------------------------------------

void qpace_set (QPace self, QPaceItem item, number_t window_ms)
{
    cape_mutex_lock (self->mutex);

    qpace_item_set (item, window_ms);

    cape_mutex_unlock (self->mutex);
}

//-----------------------------------------------------------------------------

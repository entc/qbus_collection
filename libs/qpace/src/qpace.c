#include "qpace.h"

// cape includes
#include <sys/cape_thread.h>
#include <sys/cape_mutex.h>
#include <sys/cape_time.h>
#include <sys/cape_queue.h>
#include <sys/cape_log.h>
#include <stc/cape_list.h>

#define QPACE_WEIGHT_SCALE UINT64_C(1000000000)

//-----------------------------------------------------------------------------

struct QPace_s
{
    CapeList items;
    
    CapeThread thread;
    CapeMutex mutex;
        
    number_t total_weight;
    
    uint64_t next_event_ms;
    uint64_t event_interval_ms;
    
    number_t min_interval_ms;
    number_t effective_min_interval_ms;

    int running;
    
    CapeQueue queue;
};

//-----------------------------------------------------------------------------

static void __STDCALL qpace__items_on_del (void* ptr)
{
    QPaceItem item = ptr; qpace_item_del (&item);
}

//-----------------------------------------------------------------------------

QPace qpace_new (number_t min_interval_ms)
{
    QPace self = CAPE_NEW (struct QPace_s);
    
    self->items = cape_list_new (qpace__items_on_del);

    self->thread = cape_thread_new ();
    self->mutex = cape_mutex_new ();
        
    self->total_weight = 0;
    
    self->next_event_ms = cape_time_msec ();
    self->event_interval_ms = 0;
    
    self->min_interval_ms = min_interval_ms;
    self->effective_min_interval_ms = 0;
    
    self->running = FALSE;
    self->queue = cape_queue_new (min_interval_ms);
    
    return self;
}

//-----------------------------------------------------------------------------

void qpace_del (QPace* p_self)
{
    if (*p_self)
    {
        QPace self = *p_self;
        
        qpace_stop (self);
        
        cape_queue_del (&(self->queue));
        
        cape_list_del (&self->items);
        cape_mutex_del (&self->mutex);
        cape_thread_del (&self->thread);
        
        CAPE_DEL (p_self, struct QPace_s);
    }
}

//-----------------------------------------------------------------------------

static void qpace__schedule_items (QPace self)
{
    number_t total_weight = 0;

    CapeListCursor* cursor = cape_list_cursor_new (self->items, CAPE_DIRECTION_FORW);

    while (cape_list_cursor_next (cursor))
    {
        QPaceItem item = cape_list_node_data (cursor->node);

        total_weight += qpace_item_schedule (item, QPACE_WEIGHT_SCALE);
    }

    cape_list_cursor_del (&cursor);

    self->total_weight = total_weight;
    
    if (total_weight > 0)
    {
        self->event_interval_ms = QPACE_WEIGHT_SCALE / total_weight;

        if (QPACE_WEIGHT_SCALE % total_weight)
        {
            self->event_interval_ms++;
        }

        if (self->event_interval_ms == 0)
        {
            self->event_interval_ms = 1;
        }
    }
    else
    {
        self->event_interval_ms = 100;
    }
    
    self->effective_min_interval_ms = self->min_interval_ms;
    
    if (self->effective_min_interval_ms > self->event_interval_ms)
    {
        self->effective_min_interval_ms = self->event_interval_ms;
    }
}

//-----------------------------------------------------------------------------

static QPaceItem qpace__select_item (QPace self)
{
    QPaceItem selected = NULL;
    number_t max_weight = INT64_MIN;
    
    CapeListCursor* cursor = cape_list_cursor_new (self->items, CAPE_DIRECTION_FORW);
    
    while (cape_list_cursor_next (cursor))
    {
        QPaceItem item = cape_list_node_data (cursor->node);
        
        if (qpace_item_select (item, &max_weight))
        {
            selected = item;
        }
    }
    
    cape_list_cursor_del (&cursor);
    
    if (selected)
    {
        qpace_item_selected (selected, self->total_weight);
    }
    
    return selected;
}

//-----------------------------------------------------------------------------

void __STDCALL qpace__on_event (void* ptr, number_t pos, number_t queue_size)
{
    if (queue_size > 10)
    {
        cape_log_fmt (CAPE_LL_WARN, "QPACE", "event", "more than 10 elements in queue: event will be dropped");
    }
    else
    {
        qpace_item_event ((QPaceItem)ptr);
    }
}

//-----------------------------------------------------------------------------

static int __STDCALL qpace__worker (void* ptr)
{
    QPace self = ptr;
    
    while (TRUE)
    {
        QPaceItem item = NULL;
        
        uint64_t wait_ms = 0;
        uint64_t current_time;
        
        cape_mutex_lock (self->mutex);
        
        if (FALSE == self->running)
        {
            cape_mutex_unlock (self->mutex);
            return FALSE;
        }

        current_time = cape_time_msec ();
        
        if (self->total_weight == 0)
        {
            wait_ms = 100;
        }
        else if (current_time < self->next_event_ms)
        {
            wait_ms = self->next_event_ms - current_time;
            
            if (wait_ms > 10)
            {
                wait_ms = 10;
            }
        }
        else
        {
            item = qpace__select_item (self);
            
            if (item)
            {
                self->next_event_ms += self->event_interval_ms;
                
                // Skip missed slots to avoid event bursts.
                if (self->next_event_ms <= current_time)
                {
                    self->next_event_ms =
                    current_time + self->event_interval_ms;
                }
            }
        }
        
        cape_mutex_unlock (self->mutex);
        
        if (item)
        {
            cape_queue_add (self->queue, NULL, qpace__on_event, NULL, NULL, item, 0);
        }
        else if (wait_ms > 0)
        {
            cape_thread_sleep (wait_ms);
        }
    }
}

//-----------------------------------------------------------------------------

int qpace_start_d (QPace self, CapeErr err)
{
    if (cape_queue_start (self->queue, 1, err))
    {
        return cape_err_code (err);
    }
    
    cape_mutex_lock (self->mutex);
    
    if (FALSE == self->running)
    {
        self->running = TRUE;
        self->next_event_ms = cape_time_msec ();
        
        // Start the worker while holding the mutex.
        cape_thread_start (self->thread, qpace__worker, self);
    }
    
    cape_mutex_unlock (self->mutex);
    
    return CAPE_ERR_NONE;
}

//-----------------------------------------------------------------------------

static int qpace__disable_running (QPace self)
{
    int ret = FALSE;
    
    cape_mutex_lock (self->mutex);
    
    if (TRUE == self->running)
    {
        self->running = FALSE;
        ret = TRUE;
    }
    
    cape_mutex_unlock (self->mutex);
    
    return ret;
}

//-----------------------------------------------------------------------------

void qpace_stop (QPace self)
{
    if (qpace__disable_running (self))
    {
        cape_thread_join (self->thread);
    }
}

//-----------------------------------------------------------------------------

QPaceItem qpace_add (QPace self, number_t window_ms, void* user_ptr, fct_qpace__on_event fct)
{
    QPaceItem item = qpace_item_new ();
    
    qpace_item_cb (item, user_ptr, fct);
    
    qpace_item_set (item, window_ms);

    {
        cape_mutex_lock (self->mutex);

        cape_list_push_back (self->items, (void*) item);

        qpace__schedule_items (self);

        cape_mutex_unlock (self->mutex);
    }
    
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
    
    qpace__schedule_items (self);

    cape_mutex_unlock (self->mutex);
}

//-----------------------------------------------------------------------------

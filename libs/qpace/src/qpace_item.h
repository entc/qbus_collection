#ifndef QPACE_ITEM_H
#define QPACE_ITEM_H 1

// cape includes
#include <sys/cape_types.h>
#include <sys/cape_err.h>

//-----------------------------------------------------------------------------

typedef enum
{
    QPACE_EVENT_SEND,
    QPACE_EVENT_REMOVE
}
QPACE_EVENT;

//-----------------------------------------------------------------------------

struct QPaceItem_s; typedef struct QPaceItem_s* QPaceItem;

                                    /* constructor: create a new instance of the qpace_item class */
__CAPE_LIBEX     QPaceItem          qpace_item_new         ();

                                    /* cleans and frees all memory */
__CAPE_LIBEX     void               qpace_item_del         (QPaceItem*);

//-----------------------------------------------------------------------------

typedef int    (__STDCALL *fct_qpace__on_event) (void* user_ptr, QPaceItem, QPACE_EVENT type);

__CAPE_LIBEX     void               qpace_item_cb         (QPaceItem, void* user_ptr, fct_qpace__on_event fct);

/* destructor: stops background thread, cleans and frees all memory */
__CAPE_LIBEX     void               qpace_item_set         (QPaceItem, number_t window_ms);

__CAPE_LIBEX     void               qpace_item_event       (QPaceItem, uint64_t current_time);

__CAPE_LIBEX     int                qpace_item_is_next     (QPaceItem, uint64_t* p_selected_time);

__CAPE_LIBEX     void*              qpace_item_user_ptr    (QPaceItem);

//-----------------------------------------------------------------------------

#endif

#ifndef QPACE_H
#define QPACE_H 1

// cape includes
#include <sys/cape_types.h>
#include <sys/cape_err.h>

#include "qpace_item.h"

//-----------------------------------------------------------------------------

struct QPace_s; typedef struct QPace_s* QPace;

                                    /* constructor: create a new instance of the qpace class */
__CAPE_LIBEX     QPace              qpace_new              (number_t min_interval_ms);

                                    /* destructor: stops background thread, cleans and frees all memory */
__CAPE_LIBEX     void               qpace_del              (QPace*);

//-----------------------------------------------------------------------------

                                    /* runs the scheduler as background thread */
__CAPE_LIBEX     int                qpace_start_d          (QPace, CapeErr);

                                    /* stops the background thread */
__CAPE_LIBEX     void               qpace_stop             (QPace);

//-----------------------------------------------------------------------------

                                    /* add a new frequency */
__CAPE_LIBEX     QPaceItem          qpace_add              (QPace, number_t window_ms, void* user_ptr, fct_qpace__on_event fct);

                                    /* removes the frequency */
__CAPE_LIBEX     void               qpace_rm               (QPace, QPaceItem);

                                    /* changes the frequency */
__CAPE_LIBEX     void               qpace_set              (QPace, QPaceItem, number_t window_ms);

//-----------------------------------------------------------------------------

#endif


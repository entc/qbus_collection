#ifndef __ADBL_TOOLS__H
#define __ADBL_TOOLS__H 1

#include "adbl.h"

#include "sys/cape_export.h"
#include "sys/cape_err.h"
#include "stc/cape_udc.h"

#define ADBLSYNC_TYPE__UPDATE    0
#define ADBLSYNC_TYPE__INSERT    1
#define ADBLSYNC_TYPE__DELETE    2

//-----------------------------------------------------------------------------

typedef int   (__STDCALL *fct_adbl_sync_values)          (void* user_ptr, CapeUdc values, CapeUdc item, CapeErr);
typedef int   (__STDCALL *fct_adbl_sync_update)          (void* user_ptr, AdblTrx, number_t id, CapeUdc item, CapeErr);
typedef int   (__STDCALL *fct_adbl_sync_insert)          (void* user_ptr, AdblTrx, number_t id, CapeUdc item, CapeErr);
typedef int   (__STDCALL *fct_adbl_sync_delete)          (void* user_ptr, AdblTrx, number_t id, CapeErr);

//-----------------------------------------------------------------------------

struct AdblSync_s; typedef struct AdblSync_s* AdblSync;

//-----------------------------------------------------------------------------

__CAPE_LIBEX   AdblSync           adbl_sync_new          (const CapeString table, const CapeString id_column, const CapeString unique_column, void* user_ptr, fct_adbl_sync_values on_values, fct_adbl_sync_update on_update, fct_adbl_sync_insert on_insert, fct_adbl_sync_delete on_delete);

__CAPE_LIBEX   void               adbl_sync_del          (AdblSync*);

//-----------------------------------------------------------------------------

__CAPE_LIBEX   int                adbl_sync_run          (AdblSync, AdblTrx, CapeUdc source, CapeUdc params, CapeErr err);

//-----------------------------------------------------------------------------

#endif


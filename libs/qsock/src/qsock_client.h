#ifndef __QSOCK_CLIENT__H
#define __QSOCK_CLIENT__H 1

// cape includes
#include "sys/cape_types.h"
#include <sys/cape_err.h>
#include <stc/cape_str.h>
#include <stc/cape_stream.h>
#include <sys/cape_aio.h>
//-----------------------------------------------------------------------------

struct QSockClient_s; typedef struct QSockClient_s* QSockClient;

                                    /* constructor: create a new instance of the client class */
__CAPE_LIBEX     QSockClient        qsock_client_new    (const CapeString host, int port, CapeAio aio);

                                    /* destructor: cleans and frees all memory */
__CAPE_LIBEX     void               qsock_client_del    (QSockClient*);


__CAPE_LIBEX     int                qsock_client_init   (QSockClient, CapeErr err);

__CAPE_LIBEX     int                qsock_client_run    (QSockClient, CapeErr err);

__CAPE_LIBEX     void               qsock_client_stop   (QSockClient);

//-----------------------------------------------------------------------------

typedef enum
{
    QSOCK_CLIENT_STATUS_CONNECTED       = 1,
    QSOCK_CLIENT_STATUS_DISCONNECTED    = 2,
    QSOCK_CLIENT_STATUS_RETRY           = 3,
    QSOCK_CLIENT_STATUS_RECONNECTED     = 4

} QSockClientStatus;

typedef void     (__STDCALL *fct_qsock_client__on_stat)      (void* user_ptr, QSockClientStatus status);
typedef void     (__STDCALL *fct_qsock_client__on_recv)      (void* user_ptr, const char* bufdat, number_t buflen);

__CAPE_LIBEX     void               qsock_client_cb     (QSockClient, void* user_ptr, fct_qsock_client__on_stat on_conn, fct_qsock_client__on_recv on_recv);

__CAPE_LIBEX     void               qsock_client_send   (QSockClient, CapeStream* p_buffer, int clear_buffer);

//-----------------------------------------------------------------------------

#endif

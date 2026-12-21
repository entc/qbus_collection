#include "unity.h"

#include "qsock_client.h"

// cape includes
#include <sys/cape_socket.h>
#include <sys/cape_aio.h>
#include <sys/cape_err.h>
#include <sys/cape_log.h>
#include <stc/cape_stream.h>

#include <string.h>

//-----------------------------------------------------------------------------

#define QSOCK_TEST_PORT                39127
#define QSOCK_TEST_BUFFER_SIZE         1024
#define QSOCK_TEST_WAIT_COUNT          1000
#define QSOCK_TEST_WAIT_MS             10
#define QSOCK_TEST_RECONNECT_WAIT_MS   11000

//-----------------------------------------------------------------------------

typedef struct
{
    CapeAio aio;
    CapeErr err;

    void* server;
    CapeAioItem server_item;

    void* client_socket;
    CapeAioItem client_item;

    QSockClient client;

    int connected;

    number_t status_connected;
    number_t status_disconnected;
    number_t status_retry;
    number_t status_reconnected;

    char received[QSOCK_TEST_BUFFER_SIZE];
    number_t received_size;

    char client_received[QSOCK_TEST_BUFFER_SIZE];
    number_t client_received_size;

} QSockTestContext;

//-----------------------------------------------------------------------------

static QSockTestContext test_ctx;

//-----------------------------------------------------------------------------

static void __STDCALL qsock_test__on_client_stat(void* user_ptr, QSockClientStatus status)
{
    QSockTestContext* ctx = user_ptr;

    cape_log_fmt(
        CAPE_LL_TRACE,
        "TEST",
        "client status",
        "received status: %d",
        status
    );
    
    switch (status)
    {
        case QSOCK_CLIENT_STATUS_CONNECTED:
        {
            ctx->connected = TRUE;
            ctx->status_connected++;
            break;
        }

        case QSOCK_CLIENT_STATUS_DISCONNECTED:
        {
            ctx->connected = FALSE;
            ctx->status_disconnected++;
            break;
        }

        case QSOCK_CLIENT_STATUS_RETRY:
        {
            ctx->status_retry++;
            break;
        }

        case QSOCK_CLIENT_STATUS_RECONNECTED:
        {
            ctx->connected = TRUE;
            ctx->status_reconnected++;
            break;
        }
    }
}

//-----------------------------------------------------------------------------

static void __STDCALL qsock_test__on_client_recv(void* user_ptr, const char* buffer, number_t size)
{
    QSockTestContext* ctx = user_ptr;

    if (ctx->client_received_size + size > QSOCK_TEST_BUFFER_SIZE)
    {
        return;
    }

    memcpy(
        ctx->client_received + ctx->client_received_size,
        buffer,
        size
    );

    ctx->client_received_size += size;
}

//-----------------------------------------------------------------------------

static int __STDCALL qsock_test__on_server_recv(void* user_ptr, CapeAioItem item)
{
    QSockTestContext* ctx = user_ptr;

    int run = TRUE;
    CapeErr err = cape_err_new();
    CapeStream buffer = cape_stream_new();

    while (run)
    {
        switch (cape_sock__recv(
            cape_aio_item_get(item),
            buffer,
            QSOCK_TEST_BUFFER_SIZE,
            err))
        {
            case CAPE_ERR_NONE:
            {
                number_t size = cape_stream_size(buffer);

                if (ctx->received_size + size <= QSOCK_TEST_BUFFER_SIZE)
                {
                    memcpy(
                        ctx->received + ctx->received_size,
                        cape_stream_data(buffer),
                        size
                    );

                    ctx->received_size += size;
                }

                break;
            }

            case CAPE_ERR_CONTINUE:
            {
                run = FALSE;
                break;
            }

            default:
            {
                run = FALSE;
                break;
            }
        }
    }

    cape_stream_del(&buffer);
    cape_err_del(&err);

    return TRUE;
}

//-----------------------------------------------------------------------------

static void __STDCALL qsock_test__on_server_done(void* user_ptr, CapeAioItem item)
{
    void* socket_handle = cape_aio_item_get(item);

    cape_log_fmt (CAPE_LL_TRACE, "QSOCK", "test", "try to close socket handle = (%p)", socket_handle);

    if (socket_handle)
    {
        cape_sock__close(socket_handle);
    }
}

//-----------------------------------------------------------------------------

static int __STDCALL qsock_test__on_accept(void* user_ptr, CapeAioItem item)
{
    QSockTestContext* ctx = user_ptr;

    CapeErr err = cape_err_new();

    CapeString remote_addr = NULL;
    
    void* socket_handle = cape_sock__accept(cape_aio_item_get(item), &remote_addr, err);

    if (socket_handle)
    {
        CapeAioItem client_item = cape_aio_add(
            ctx->aio,
            socket_handle,
            CAPE_AIO_MODE__RECV,
            err
        );

        if (client_item)
        {
            ctx->client_socket = socket_handle;
            ctx->client_item = client_item;

            cape_aio_item_set(
                client_item,
                ctx,
                qsock_test__on_server_recv,
                NULL,
                qsock_test__on_server_done
            );

            // Send greeting to the client.
            {
                CapeStream buffer = cape_stream_new();

                cape_stream_append_buf(buffer, "hello", 5);

                cape_sock__send(socket_handle, buffer, err);

                cape_stream_del(&buffer);
            }
        }
        else
        {
            cape_sock__close(socket_handle);
        }
    }

    cape_str_del (&remote_addr);
    cape_err_del(&err);

    return TRUE;
}

//-----------------------------------------------------------------------------

static void qsock_test__on_done (void* user_ptr, CapeAioItem item)
{
    QSockTestContext* ctx = user_ptr;

    cape_log_msg(CAPE_LL_TRACE, "TEST", "server", "close server socket");
    
    {
        void* socket_handle = cape_aio_item_get(item);

        if (socket_handle)
        {
            cape_sock__close(socket_handle);
        }
    }
}

//-----------------------------------------------------------------------------

static void qsock_test__start_server(void)
{
    CapeErr err = cape_err_new();

    test_ctx.server = cape_sock__tcp__srv_new(
        "127.0.0.1",
        QSOCK_TEST_PORT,
        err
    );

    TEST_ASSERT_NOT_NULL(test_ctx.server);

    test_ctx.server_item = cape_aio_add(
        test_ctx.aio,
        test_ctx.server,
        CAPE_AIO_MODE__RECV,
        err
    );

    TEST_ASSERT_NOT_NULL(test_ctx.server_item);

    cape_aio_item_set(
        test_ctx.server_item,
        &test_ctx,
        qsock_test__on_accept,
        NULL,
        qsock_test__on_done
    );

    cape_err_del(&err);
}

//-----------------------------------------------------------------------------

static void qsock_test__next(void)
{
    cape_aio_next (test_ctx.aio, QSOCK_TEST_WAIT_MS, test_ctx.err);
}

//-----------------------------------------------------------------------------

static void qsock_test__wait_no_reconnect(void)
{
    number_t start_ms = cape_time_msec();

    while (cape_time_msec() - start_ms < QSOCK_TEST_RECONNECT_WAIT_MS)
    {
        qsock_test__next();
    }
}

//-----------------------------------------------------------------------------

static void qsock_test__stop_server(void)
{
    if (test_ctx.server_item)
    {
        cape_aio_rm__item(test_ctx.aio, &test_ctx.server_item);
    }

    test_ctx.server = NULL;
}

//-----------------------------------------------------------------------------

static void qsock_test__close_server_connection(void)
{
    cape_log_fmt (CAPE_LL_TRACE, "QSOCK", "test", "close server connection, item = (%p)", test_ctx.client_item);

    if (test_ctx.client_item)
    {
        cape_aio_rm__item(test_ctx.aio, &test_ctx.client_item);
    }

    test_ctx.client_socket = NULL;
}

//-----------------------------------------------------------------------------

static void qsock_test__wait_server_connection(void)
{
    number_t i;

    for (i = 0; i < QSOCK_TEST_WAIT_COUNT; i++)
    {
        if (test_ctx.client_item)
        {
            return;
        }

        qsock_test__next();
    }

    TEST_ASSERT_NOT_NULL(test_ctx.client_item);
}

//-----------------------------------------------------------------------------

static void qsock_test__wait_status(number_t* status_count, number_t expected_count)
{
    number_t i;

    for (i = 0; i < QSOCK_TEST_WAIT_COUNT; i++)
    {
        if (*status_count >= expected_count)
        {
            return;
        }

        qsock_test__next();
    }

    TEST_ASSERT_GREATER_OR_EQUAL(expected_count, *status_count);
}

//-----------------------------------------------------------------------------

static void qsock_test__init(void)
{
    memset(&test_ctx, 0, sizeof(QSockTestContext));

    test_ctx.err = cape_err_new();
    test_ctx.aio = cape_aio_new();

    TEST_ASSERT_NOT_NULL(test_ctx.err);
    TEST_ASSERT_NOT_NULL(test_ctx.aio);

    // Initialize AIO before adding any items.
    TEST_ASSERT_EQUAL(
        CAPE_ERR_NONE,
        cape_aio_init(test_ctx.aio, test_ctx.err)
    );

    qsock_test__start_server();

    test_ctx.client = qsock_client_new(
        "127.0.0.1",
        QSOCK_TEST_PORT,
        test_ctx.aio
    );

    TEST_ASSERT_NOT_NULL(test_ctx.client);

    qsock_client_cb(
        test_ctx.client,
        &test_ctx,
        qsock_test__on_client_stat,
        qsock_test__on_client_recv
    );
}

//-----------------------------------------------------------------------------

static void qsock_test__cleanup(void)
{
    if (test_ctx.client)
    {
        qsock_client_del(&test_ctx.client);
    }

    cape_aio_del(&test_ctx.aio);
    cape_err_del(&test_ctx.err);
}

//-----------------------------------------------------------------------------

static void qsock_test__start_client(void)
{
    TEST_ASSERT_EQUAL(
        CAPE_ERR_NONE,
        qsock_client_init(test_ctx.client, test_ctx.err)
    );
}

//-----------------------------------------------------------------------------

static void qsock_test__wait_connected(void)
{
    number_t i;

    for (i = 0; i < QSOCK_TEST_WAIT_COUNT; i++)
    {
        if (test_ctx.connected)
        {
            return;
        }

        qsock_test__next();
    }

    TEST_ASSERT_TRUE(test_ctx.connected);
}

//-----------------------------------------------------------------------------

static void qsock_test__wait_server_received(number_t expected_size)
{
    number_t i;

    for (i = 0; i < QSOCK_TEST_WAIT_COUNT; i++)
    {
        if (test_ctx.received_size >= expected_size)
        {
            return;
        }

        qsock_test__next();
    }

    TEST_ASSERT_GREATER_OR_EQUAL(
        expected_size,
        test_ctx.received_size
    );
}

//-----------------------------------------------------------------------------

static void qsock_test__wait_client_received(number_t expected_size)
{
    number_t i;

    for (i = 0; i < QSOCK_TEST_WAIT_COUNT; i++)
    {
        if (test_ctx.client_received_size >= expected_size)
        {
            return;
        }

        qsock_test__next();
    }

    TEST_ASSERT_GREATER_OR_EQUAL(
        expected_size,
        test_ctx.client_received_size
    );
}

//-----------------------------------------------------------------------------

static CapeStream qsock_test__buffer(const char* value)
{
    CapeStream buffer = cape_stream_new();

    cape_stream_append_buf(
        buffer,
        value,
        strlen(value)
    );

    return buffer;
}

//-----------------------------------------------------------------------------

void setUp(void)
{
    qsock_test__init();
}

//-----------------------------------------------------------------------------

void tearDown(void)
{
    qsock_test__cleanup();
}

//-----------------------------------------------------------------------------

void test_qsock_client_aio_connect(void)
{
    qsock_test__start_client();

    qsock_test__wait_connected();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_disconnected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_retry);
    TEST_ASSERT_EQUAL(0, test_ctx.status_reconnected);
}

//-----------------------------------------------------------------------------

void test_qsock_client_send(void)
{
    CapeStream buffer = qsock_test__buffer("test-send");

    qsock_client_send(
        test_ctx.client,
        &buffer,
        FALSE
    );

    TEST_ASSERT_NULL(buffer);

    qsock_test__start_client();

    qsock_test__wait_connected();
    qsock_test__wait_server_received(9);

    TEST_ASSERT_EQUAL_STRING("test-send", test_ctx.received);
}

//-----------------------------------------------------------------------------

void test_qsock_client_recv(void)
{
    qsock_test__start_client();

    qsock_test__wait_connected();
    qsock_test__wait_client_received(5);

    TEST_ASSERT_EQUAL_STRING("hello", test_ctx.client_received);
}

//-----------------------------------------------------------------------------

void test_qsock_client_send_multiple(void)
{
    CapeStream buffer;

    buffer = qsock_test__buffer("first");
    qsock_client_send(test_ctx.client, &buffer, FALSE);
    TEST_ASSERT_NULL(buffer);

    buffer = qsock_test__buffer("second");
    qsock_client_send(test_ctx.client, &buffer, FALSE);
    TEST_ASSERT_NULL(buffer);

    buffer = qsock_test__buffer("third");
    qsock_client_send(test_ctx.client, &buffer, FALSE);
    TEST_ASSERT_NULL(buffer);

    qsock_test__start_client();

    qsock_test__wait_connected();
    qsock_test__wait_server_received(16);

    TEST_ASSERT_EQUAL_STRING(
        "firstsecondthird",
        test_ctx.received
    );
}

//-----------------------------------------------------------------------------

void test_qsock_client_send_clear_buffer(void)
{
    CapeStream buffer;

    buffer = qsock_test__buffer("discard-me");
    qsock_client_send(test_ctx.client, &buffer, FALSE);
    TEST_ASSERT_NULL(buffer);

    buffer = qsock_test__buffer("keep-me");
    qsock_client_send(test_ctx.client, &buffer, TRUE);
    TEST_ASSERT_NULL(buffer);

    qsock_test__start_client();

    qsock_test__wait_connected();
    qsock_test__wait_server_received(7);

    TEST_ASSERT_EQUAL_STRING(
        "keep-me",
        test_ctx.received
    );
}

//-----------------------------------------------------------------------------

void test_qsock_client_disconnect(void)
{
    qsock_test__start_client();

    qsock_test__wait_connected();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);

    qsock_test__wait_server_connection ();
    
    qsock_test__close_server_connection();

    qsock_test__wait_status(&test_ctx.status_disconnected, 1);

    TEST_ASSERT_EQUAL(1, test_ctx.status_disconnected);
    TEST_ASSERT_FALSE(test_ctx.connected);
}

//-----------------------------------------------------------------------------

void test_qsock_client_retry(void)
{
    qsock_test__stop_server();

    qsock_test__start_client();

    qsock_test__wait_status(&test_ctx.status_retry, 1);

    TEST_ASSERT_EQUAL(0, test_ctx.status_connected);
    TEST_ASSERT_EQUAL(1, test_ctx.status_retry);
}

//-----------------------------------------------------------------------------

void test_qsock_client_reconnect(void)
{
    qsock_test__start_client();

    qsock_test__wait_connected();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);

    qsock_test__wait_server_connection ();
    
    qsock_test__close_server_connection();

    qsock_test__wait_status(&test_ctx.status_disconnected, 1);

    qsock_test__stop_server();

    qsock_test__start_server();

    qsock_test__wait_status(&test_ctx.status_reconnected, 1);

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);
    TEST_ASSERT_EQUAL(1, test_ctx.status_disconnected);
    TEST_ASSERT_EQUAL(1, test_ctx.status_reconnected);
    TEST_ASSERT_TRUE(test_ctx.connected);
}

//-----------------------------------------------------------------------------

void test_qsock_client_stop_reconnecting(void)
{
    qsock_test__start_client();

    qsock_test__wait_connected();
    qsock_test__wait_server_connection();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);

    qsock_test__close_server_connection();

    qsock_test__wait_status(&test_ctx.status_disconnected, 1);

    TEST_ASSERT_EQUAL(1, test_ctx.status_disconnected);
    TEST_ASSERT_FALSE(test_ctx.connected);

    qsock_client_stop(test_ctx.client);

    qsock_test__wait_no_reconnect();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);
    TEST_ASSERT_EQUAL(1, test_ctx.status_disconnected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_retry);
    TEST_ASSERT_FALSE(test_ctx.connected);
}

//-----------------------------------------------------------------------------

void test_qsock_client_stop_connected(void)
{
    qsock_test__start_client();

    qsock_test__wait_connected();
    qsock_test__wait_server_connection();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);

    qsock_client_stop(test_ctx.client);

    qsock_test__wait_no_reconnect();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_disconnected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_retry);
    TEST_ASSERT_EQUAL(0, test_ctx.status_reconnected);
}

//-----------------------------------------------------------------------------

void test_qsock_client_del_connected(void)
{
    qsock_test__start_client();

    qsock_test__wait_connected();
    qsock_test__wait_server_connection();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);

    qsock_client_del(&test_ctx.client);

    TEST_ASSERT_NULL(test_ctx.client);

    qsock_test__wait_no_reconnect();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_disconnected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_retry);
    TEST_ASSERT_EQUAL(0, test_ctx.status_reconnected);
}

//-----------------------------------------------------------------------------

void test_qsock_client_stop_multiple(void)
{
    qsock_test__start_client();

    qsock_test__wait_connected();
    qsock_test__wait_server_connection();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);

    qsock_client_stop(test_ctx.client);
    qsock_client_stop(test_ctx.client);

    qsock_test__wait_no_reconnect();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_disconnected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_retry);
    TEST_ASSERT_EQUAL(0, test_ctx.status_reconnected);
}

//-----------------------------------------------------------------------------

void test_qsock_client_del_reconnecting(void)
{
    qsock_test__start_client();

    qsock_test__wait_connected();
    qsock_test__wait_server_connection();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);

    qsock_test__close_server_connection();

    qsock_test__wait_status(&test_ctx.status_disconnected, 1);

    TEST_ASSERT_EQUAL(1, test_ctx.status_disconnected);
    TEST_ASSERT_FALSE(test_ctx.connected);

    qsock_client_del(&test_ctx.client);

    TEST_ASSERT_NULL(test_ctx.client);

    qsock_test__wait_no_reconnect();

    TEST_ASSERT_EQUAL(1, test_ctx.status_connected);
    TEST_ASSERT_EQUAL(1, test_ctx.status_disconnected);
    TEST_ASSERT_EQUAL(0, test_ctx.status_retry);
}

//-----------------------------------------------------------------------------

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_qsock_client_aio_connect);
    RUN_TEST(test_qsock_client_send);
    RUN_TEST(test_qsock_client_recv);
    RUN_TEST(test_qsock_client_send_multiple);
    RUN_TEST(test_qsock_client_send_clear_buffer);
    RUN_TEST(test_qsock_client_disconnect);
    RUN_TEST(test_qsock_client_retry);
    RUN_TEST(test_qsock_client_reconnect);
    RUN_TEST(test_qsock_client_stop_reconnecting);
    RUN_TEST(test_qsock_client_del_reconnecting);
    RUN_TEST(test_qsock_client_stop_connected);
    RUN_TEST(test_qsock_client_del_connected);
    RUN_TEST(test_qsock_client_stop_multiple);

    return UNITY_END();
}

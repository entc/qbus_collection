
#include "unity.h"
#include "qsock_client.h"

#include <sys/cape_err.h>
#include <sys/cape_aio.h>

//-----------------------------------------------------------------------------

void setUp(void)
{
}

//-----------------------------------------------------------------------------

void tearDown(void)
{
}

//-----------------------------------------------------------------------------

void test_qsock_client_new_del(void)
{
    QSockClient client = qsock_client_new("127.0.0.1", 12345, NULL);

    TEST_ASSERT_NOT_NULL(client);

    qsock_client_del(&client);

    TEST_ASSERT_NULL(client);
}

//-----------------------------------------------------------------------------

void test_qsock_client_del_null(void)
{
    QSockClient client = NULL;

    qsock_client_del(&client);

    TEST_ASSERT_NULL(client);
}

//-----------------------------------------------------------------------------

void test_qsock_client_init_wrong_state(void)
{
    QSockClient client = qsock_client_new("127.0.0.1", 12345, NULL);

    CapeErr err = cape_err_new();

    TEST_ASSERT_NOT_NULL(client);

    TEST_ASSERT_EQUAL(
        CAPE_ERR_WRONG_STATE,
        qsock_client_init(client, err)
    );

    cape_err_del(&err);
    qsock_client_del(&client);
}

//-----------------------------------------------------------------------------

void test_qsock_client_run_wrong_state(void)
{
    CapeAio aio = cape_aio_new();

    QSockClient client = qsock_client_new("127.0.0.1", 12345, aio);

    CapeErr err = cape_err_new();

    TEST_ASSERT_NOT_NULL(client);

    TEST_ASSERT_EQUAL(
        CAPE_ERR_WRONG_STATE,
        qsock_client_run(client, err)
    );

    cape_err_del(&err);

    qsock_client_del(&client);

    // AIO is externally owned and must still be released by the caller.
    cape_aio_del(&aio);

    TEST_ASSERT_NULL(aio);
}

//-----------------------------------------------------------------------------

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_qsock_client_new_del);
    RUN_TEST(test_qsock_client_del_null);
    RUN_TEST(test_qsock_client_init_wrong_state);
    RUN_TEST(test_qsock_client_run_wrong_state);

    return UNITY_END();
}

//-----------------------------------------------------------------------------


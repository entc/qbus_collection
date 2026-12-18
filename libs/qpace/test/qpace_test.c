
#include <stdint.h>

#include "unity.h"
#include "qpace.h"

void test_qpace_equal_frequencies (void);
void test_qpace_different_frequencies (void);
void test_qpace_scheduler_set (void);
void test_qpace_queue_slow_callback (void);
void test_qpace_queue_overload (void);

//-----------------------------------------------------------------------------

typedef struct
{
    uint32_t event_count;
    uint32_t remove_count;
    QPaceItem last_item;
    QPACE_EVENT last_event;
} QPaceTestContext;

//-----------------------------------------------------------------------------

static int __STDCALL qpace_test__on_event (
    void* user_ptr,
    QPaceItem item,
    QPACE_EVENT type
)
{
    QPaceTestContext* context = user_ptr;

    context->last_item = item;
    context->last_event = type;

    if (type == QPACE_EVENT_REMOVE)
    {
        context->remove_count++;
    }
    else
    {
        context->event_count++;
    }

    return TRUE;
}

//-----------------------------------------------------------------------------

void setUp (void)
{
}

//-----------------------------------------------------------------------------

void tearDown (void)
{
}

//-----------------------------------------------------------------------------

void test_qpace_create_delete (void)
{
    QPace self = qpace_new (100);

    TEST_ASSERT_NOT_NULL (self);

    qpace_del (&self);

    TEST_ASSERT_NULL (self);
}

//-----------------------------------------------------------------------------

void test_qpace_add_item (void)
{
    QPace self = qpace_new (100);

    QPaceTestContext context = {0};

    QPaceItem item = qpace_add (
        self,
        100,
        &context,
        qpace_test__on_event
    );

    TEST_ASSERT_NOT_NULL (item);

    qpace_del (&self);
}

//-----------------------------------------------------------------------------

void test_qpace_set_item (void)
{
    QPace self = qpace_new (100);

    QPaceTestContext context = {0};

    QPaceItem item = qpace_add (
        self,
        100,
        &context,
        qpace_test__on_event
    );

    TEST_ASSERT_NOT_NULL (item);

    qpace_set (self, item, 200);

    qpace_del (&self);
}

//-----------------------------------------------------------------------------

void test_qpace_start_stop (void)
{
    CapeErr err = cape_err_new ();
    
    QPace self = qpace_new (100);

    TEST_ASSERT_NOT_NULL (self);

    qpace_start_d (self, err);

    qpace_stop (self);

    qpace_del (&self);

    TEST_ASSERT_NULL (self);
    
    cape_err_del (&err);
}

int main (void)
{
    UNITY_BEGIN ();

    RUN_TEST (test_qpace_create_delete);
    RUN_TEST (test_qpace_add_item);
    RUN_TEST (test_qpace_set_item);
    RUN_TEST (test_qpace_start_stop);
    RUN_TEST (test_qpace_equal_frequencies);
    RUN_TEST (test_qpace_different_frequencies);
    RUN_TEST (test_qpace_scheduler_set);
    RUN_TEST (test_qpace_queue_slow_callback);
    RUN_TEST (test_qpace_queue_overload);
    
    return UNITY_END ();
}

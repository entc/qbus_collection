
#include <stdint.h>
#include <inttypes.h>

#include "unity.h"
#include "qpace.h"

#include <sys/cape_thread.h>
#include <sys/cape_time.h>
#include <sys/cape_log.h>

//-----------------------------------------------------------------------------

#define QPACE_QUEUE_TEST_ITEM_COUNT       2
#define QPACE_QUEUE_TEST_WINDOW_MS        1000
#define QPACE_QUEUE_TEST_CALLBACK_MS       500
#define QPACE_QUEUE_TEST_RUNTIME_MS      15000
#define QPACE_QUEUE_TEST_DRAIN_MS         3000

//-----------------------------------------------------------------------------

typedef struct
{
    uint32_t item_id;
    uint32_t event_count;

    uint64_t first_event_ms;
    uint64_t last_event_ms;

} QPaceQueueTestItem;

//-----------------------------------------------------------------------------

typedef struct
{
    QPaceQueueTestItem* item;

} QPaceQueueTestContext;

//-----------------------------------------------------------------------------

static int __STDCALL qpace_queue_test__on_event (
    void* user_ptr,
    QPaceItem item,
    QPACE_EVENT type
)
{
    QPaceQueueTestContext* context = user_ptr;
    QPaceQueueTestItem* stats = context->item;

    (void)item;

    if (type == QPACE_EVENT_REMOVE)
    {
        return TRUE;
    }

    uint64_t current_time = cape_time_msec ();

    if (stats->event_count == 0)
    {
        stats->first_event_ms = current_time;
    }

    stats->last_event_ms = current_time;
    stats->event_count++;

    // Simulate a slow callback on item 0.
    if (stats->item_id == 0)
    {
        cape_thread_sleep (QPACE_QUEUE_TEST_CALLBACK_MS);
    }

    return TRUE;
}

//-----------------------------------------------------------------------------

void test_qpace_queue_slow_callback (void)
{
    CapeErr err = cape_err_new();
    
    QPace self = qpace_new (100);

    QPaceQueueTestItem item_stats[QPACE_QUEUE_TEST_ITEM_COUNT] = {0};
    QPaceQueueTestContext contexts[QPACE_QUEUE_TEST_ITEM_COUNT] = {0};

    QPaceItem items[QPACE_QUEUE_TEST_ITEM_COUNT] = {0};

    TEST_ASSERT_NOT_NULL (self);

    for (uint32_t i = 0; i < QPACE_QUEUE_TEST_ITEM_COUNT; i++)
    {
        item_stats[i].item_id = i;

        contexts[i].item = &item_stats[i];

        items[i] = qpace_add (
            self,
            QPACE_QUEUE_TEST_WINDOW_MS,
            &contexts[i],
            qpace_queue_test__on_event
        );

        TEST_ASSERT_NOT_NULL (items[i]);
    }

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Queue",
        "Starting slow callback test"
    );

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Queue",
        "Two items, window %u ms, item 0 callback %u ms",
        QPACE_QUEUE_TEST_WINDOW_MS,
        QPACE_QUEUE_TEST_CALLBACK_MS
    );

    uint64_t start_time = cape_time_msec ();

    qpace_start_d (self, err);

    // Run the scheduler.
    cape_thread_sleep (QPACE_QUEUE_TEST_RUNTIME_MS);

    qpace_stop (self);

    uint64_t scheduler_end = cape_time_msec ();

    // Allow the queue worker to process pending events.
    cape_thread_sleep (QPACE_QUEUE_TEST_DRAIN_MS);

    uint64_t finish_time = cape_time_msec ();

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Queue",
        "Scheduler runtime: %" PRIu64 " ms",
        scheduler_end - start_time
    );

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Queue",
        "Finished after %" PRIu64 " ms",
        finish_time - start_time
    );

    uint32_t total_events = 0;

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Queue",
        "Item | Callback ms | Events"
    );

    for (uint32_t i = 0; i < QPACE_QUEUE_TEST_ITEM_COUNT; i++)
    {
        QPaceQueueTestItem* stats = &item_stats[i];

        total_events += stats->event_count;

        cape_log_fmt (
            CAPE_LL_INFO,
            "QPACE",
            "Queue",
            "%4u | %11u | %6u",
            i,
            i == 0 ? QPACE_QUEUE_TEST_CALLBACK_MS : 0,
            stats->event_count
        );
    }

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Queue",
        "Total callbacks: %u",
        total_events
    );

    // Verify that both items were processed.
    TEST_ASSERT_TRUE_MESSAGE (
        item_stats[0].event_count >= 14 &&
        item_stats[0].event_count <= 16,
        "Slow callback item event count is incorrect"
    );

    TEST_ASSERT_TRUE_MESSAGE (
        item_stats[1].event_count >= 14 &&
        item_stats[1].event_count <= 16,
        "Fast callback item event count is incorrect"
    );

    TEST_ASSERT_TRUE_MESSAGE (
        total_events >= 28 && total_events <= 32,
        "Total callback count is incorrect"
    );

    qpace_del (&self);
    cape_err_del (&err);
}

//-----------------------------------------------------------------------------

#define QPACE_QUEUE_OVERLOAD_ITEM_COUNT       2
#define QPACE_QUEUE_OVERLOAD_WINDOW_MS        100
#define QPACE_QUEUE_OVERLOAD_CALLBACK_MS     1000
#define QPACE_QUEUE_OVERLOAD_RUNTIME_MS      5000
#define QPACE_QUEUE_OVERLOAD_DRAIN_MS        3000

//-----------------------------------------------------------------------------

static int qpace_test__queue_overload_on_event (
    void* user_ptr,
    QPaceItem item,
    QPACE_EVENT type
)
{
    QPaceQueueTestContext* context = (QPaceQueueTestContext*) user_ptr;

    (void) item;

    if (type == QPACE_EVENT_REMOVE)
    {
        return TRUE;
    }

    QPaceQueueTestItem* test_item = context->item;

    test_item->event_count++;

    if (test_item->first_event_ms == 0)
    {
        test_item->first_event_ms = cape_time_msec();
    }

    test_item->last_event_ms = cape_time_msec();

    cape_thread_sleep (QPACE_QUEUE_OVERLOAD_CALLBACK_MS);

    return TRUE;
}

//-----------------------------------------------------------------------------

void test_qpace_queue_overload (void)
{
    CapeErr err = cape_err_new ();
    
    QPace self = qpace_new (100);

    QPaceQueueTestItem items[QPACE_QUEUE_OVERLOAD_ITEM_COUNT] = { 0 };
    QPaceQueueTestContext contexts[QPACE_QUEUE_OVERLOAD_ITEM_COUNT] = { 0 };

    for (uint32_t i = 0; i < QPACE_QUEUE_OVERLOAD_ITEM_COUNT; i++)
    {
        items[i].item_id = i;
        contexts[i].item = &items[i];

        qpace_add (
            self,
            QPACE_QUEUE_OVERLOAD_WINDOW_MS,
            &contexts[i],
            qpace_test__queue_overload_on_event
        );
    }

    uint64_t start_ms = cape_time_msec ();

    qpace_start_d (self, err);

    cape_thread_sleep (QPACE_QUEUE_OVERLOAD_RUNTIME_MS);

    qpace_stop (self);

    uint64_t scheduler_end_ms = cape_time_msec ();

    cape_thread_sleep (QPACE_QUEUE_OVERLOAD_DRAIN_MS);

    uint64_t end_ms = cape_time_msec ();

    uint32_t total_callbacks = 0;

    cape_log_fmt (
        CAPE_LL_INFO,
                  "QPACE",
                  "Queue",
        "Scheduler runtime: %" PRIu64 " ms",
        scheduler_end_ms - start_ms
    );

    cape_log_fmt (
        CAPE_LL_INFO,
                  "QPACE",
                  "Queue",
        "Finished after %" PRIu64 " ms",
        end_ms - start_ms
    );

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Queue overload",
        "Item | Callback ms | Events"
    );

    for (uint32_t i = 0; i < QPACE_QUEUE_OVERLOAD_ITEM_COUNT; i++)
    {
        total_callbacks += items[i].event_count;

        cape_log_fmt (
            CAPE_LL_INFO,
                      "QPACE",
                      "Queue",
            "%4u | %11u | %6u",
            items[i].item_id,
            QPACE_QUEUE_OVERLOAD_CALLBACK_MS,
            items[i].event_count
        );
    }

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Queue overload",
        "Total callbacks: %u",
        total_callbacks
    );

    qpace_del (&self);
    
    cape_err_del (&err);

    // The scheduler must have continued running for the complete test period.
    TEST_ASSERT_TRUE (
        scheduler_end_ms - start_ms >= QPACE_QUEUE_OVERLOAD_RUNTIME_MS
    );

    // The callback worker must have processed events.
    TEST_ASSERT_TRUE (total_callbacks > 0);
}

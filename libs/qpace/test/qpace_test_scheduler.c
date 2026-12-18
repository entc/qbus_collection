
#include <stdint.h>
#include <inttypes.h>

#include "unity.h"
#include "qpace.h"

#include <sys/cape_thread.h>
#include <sys/cape_time.h>
#include <sys/cape_log.h>

//-----------------------------------------------------------------------------

#define QPACE_SCHEDULER_ITEM_COUNT       2
#define QPACE_SCHEDULER_INITIAL_WINDOW   1000
#define QPACE_SCHEDULER_NEW_WINDOW       500

#define QPACE_SCHEDULER_INITIAL_MS       10000
#define QPACE_SCHEDULER_SETTLE_MS         2000
#define QPACE_SCHEDULER_MEASURE_MS       20000

#define QPACE_SCHEDULER_MAX_EVENTS        512

//-----------------------------------------------------------------------------

typedef struct
{
    uint32_t item_id;
    uint64_t timestamp_ms;

} QPaceSchedulerEvent;

//-----------------------------------------------------------------------------

typedef struct
{
    QPaceSchedulerEvent events[QPACE_SCHEDULER_MAX_EVENTS];
    uint32_t event_count;

} QPaceSchedulerRecorder;

//-----------------------------------------------------------------------------

typedef struct
{
    QPaceSchedulerRecorder* recorder;
    uint32_t item_id;

} QPaceSchedulerContext;

//-----------------------------------------------------------------------------

static int __STDCALL qpace_scheduler__on_event (
    void* user_ptr,
    QPaceItem item,
    QPACE_EVENT type
)
{
    QPaceSchedulerContext* context = user_ptr;
    QPaceSchedulerRecorder* recorder = context->recorder;

    (void)item;

    if (type == QPACE_EVENT_REMOVE)
    {
        return TRUE;
    }

    if (recorder->event_count < QPACE_SCHEDULER_MAX_EVENTS)
    {
        QPaceSchedulerEvent* event =
            &recorder->events[recorder->event_count++];

        event->item_id = context->item_id;
        event->timestamp_ms = cape_time_msec ();
    }

    return TRUE;
}

//-----------------------------------------------------------------------------

void test_qpace_scheduler_set (void)
{
    CapeErr err = cape_err_new ();
    
    QPace self = qpace_new (100);

    QPaceSchedulerRecorder recorder = {0};

    QPaceSchedulerContext contexts[QPACE_SCHEDULER_ITEM_COUNT] = {0};

    QPaceItem items[QPACE_SCHEDULER_ITEM_COUNT] = {0};

    uint32_t initial_counts[QPACE_SCHEDULER_ITEM_COUNT] = {0};
    uint32_t changed_counts[QPACE_SCHEDULER_ITEM_COUNT] = {0};

    TEST_ASSERT_NOT_NULL (self);

    // Add two items with the same initial frequency.

    for (uint32_t i = 0; i < QPACE_SCHEDULER_ITEM_COUNT; i++)
    {
        contexts[i].recorder = &recorder;
        contexts[i].item_id = i;

        items[i] = qpace_add (
            self,
            QPACE_SCHEDULER_INITIAL_WINDOW,
            &contexts[i],
            qpace_scheduler__on_event
        );

        TEST_ASSERT_NOT_NULL (items[i]);
    }

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Scheduler",
        "Starting dynamic frequency test"
    );

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Scheduler",
        "Initial: both items use %u ms",
        QPACE_SCHEDULER_INITIAL_WINDOW
    );

    uint64_t start_time = cape_time_msec ();

    qpace_start_d (self, err);

    // Run with the initial frequencies.

    cape_thread_sleep (QPACE_SCHEDULER_INITIAL_MS);

    // Change the frequency of item 0 while the scheduler is running.

    qpace_set (
        self,
        items[0],
        QPACE_SCHEDULER_NEW_WINDOW
    );

    uint64_t change_time = cape_time_msec ();

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Scheduler",
        "Changed item 0 to %u ms",
        QPACE_SCHEDULER_NEW_WINDOW
    );

    // Allow the scheduler to settle after the change.

    cape_thread_sleep (QPACE_SCHEDULER_SETTLE_MS);

    uint64_t measure_start = cape_time_msec ();

    // Measure the new frequency distribution.

    cape_thread_sleep (QPACE_SCHEDULER_MEASURE_MS);

    uint64_t measure_end = cape_time_msec ();

    qpace_stop (self);

    uint64_t runtime = cape_time_msec () - start_time;

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Scheduler",
        "Finished after %" PRIu64 " ms",
        runtime
    );

    // Evaluate recorded events.

    for (uint32_t i = 0; i < recorder.event_count; i++)
    {
        QPaceSchedulerEvent* event = &recorder.events[i];

        if (event->timestamp_ms >= start_time &&
            event->timestamp_ms < change_time)
        {
            initial_counts[event->item_id]++;
        }

        if (event->timestamp_ms >= measure_start &&
            event->timestamp_ms <= measure_end)
        {
            changed_counts[event->item_id]++;
        }
    }

    // Log initial distribution.

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Scheduler",
        "Initial frequency"
    );

    for (uint32_t i = 0; i < QPACE_SCHEDULER_ITEM_COUNT; i++)
    {
        cape_log_fmt (
            CAPE_LL_INFO,
            "QPACE",
            "Scheduler",
            "Item %u: %u events",
            i,
            initial_counts[i]
        );
    }

    // Log changed distribution.

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Scheduler",
        "Changed frequency"
    );

    for (uint32_t i = 0; i < QPACE_SCHEDULER_ITEM_COUNT; i++)
    {
        cape_log_fmt (
            CAPE_LL_INFO,
            "QPACE",
            "Scheduler",
            "Item %u: %u events",
            i,
            changed_counts[i]
        );
    }

    uint32_t total_changed =
        changed_counts[0] + changed_counts[1];

    uint64_t expected_global_interval =
        QPACE_SCHEDULER_NEW_WINDOW * 2 /
        3;

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Scheduler",
        "Changed total: %u events, expected global interval: %" PRIu64 " ms",
        total_changed,
        expected_global_interval
    );

    qpace_del (&self);

    // Verify initial distribution.

    TEST_ASSERT_TRUE_MESSAGE (
        initial_counts[0] >= 9 && initial_counts[0] <= 11,
        "Initial frequency of item 0 is incorrect"
    );

    TEST_ASSERT_TRUE_MESSAGE (
        initial_counts[1] >= 9 && initial_counts[1] <= 11,
        "Initial frequency of item 1 is incorrect"
    );

    // Verify changed distribution.

    TEST_ASSERT_TRUE_MESSAGE (
        changed_counts[0] >= 38 && changed_counts[0] <= 42,
        "Changed frequency of item 0 is incorrect"
    );

    TEST_ASSERT_TRUE_MESSAGE (
        changed_counts[1] >= 18 && changed_counts[1] <= 22,
        "Frequency of unchanged item 1 is incorrect"
    );

    TEST_ASSERT_TRUE_MESSAGE (
        total_changed >= 56 && total_changed <= 64,
        "Total event frequency after qpace_set is incorrect"
    );
    
    cape_err_del (&err);
}


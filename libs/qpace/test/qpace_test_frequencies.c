
#include <stdint.h>
#include <inttypes.h>

#include "unity.h"
#include "qpace.h"

#include <sys/cape_thread.h>
#include <sys/cape_time.h>
#include <sys/cape_log.h>

//-----------------------------------------------------------------------------

#define QPACE_TEST_ITEM_COUNT  10
#define QPACE_TEST_WINDOW_MS   1000
#define QPACE_TEST_RUNTIME_MS  60000

//-----------------------------------------------------------------------------

typedef struct
{
    uint32_t event_count;

    uint64_t first_event_ms;
    uint64_t last_event_ms;

    uint64_t min_interval_ms;
    uint64_t max_interval_ms;
    uint64_t total_interval_ms;

} QPaceTestItem;

//-----------------------------------------------------------------------------

typedef struct
{
    uint64_t first_event_ms;
    uint64_t last_event_ms;

    uint64_t min_interval_ms;
    uint64_t max_interval_ms;
    uint64_t total_interval_ms;

    uint64_t event_count;

} QPaceTestStats;

//-----------------------------------------------------------------------------

typedef struct
{
    QPaceTestItem* item;
    QPaceTestStats* global;

} QPaceTestContext;

//-----------------------------------------------------------------------------

static int __STDCALL qpace_test__on_event (
    void* user_ptr,
    QPaceItem item,
    QPACE_EVENT type
)
{
    QPaceTestContext* context = user_ptr;
    QPaceTestItem* item_stats = context->item;
    QPaceTestStats* global_stats = context->global;

    (void)item;

    if (type == QPACE_EVENT_REMOVE)
    {
        return TRUE;
    }

    uint64_t current_time = cape_time_msec ();

    // Update item statistics

    if (item_stats->event_count == 0)
    {
        item_stats->first_event_ms = current_time;
    }
    else
    {
        uint64_t interval = current_time - item_stats->last_event_ms;

        item_stats->total_interval_ms += interval;

        if (item_stats->event_count == 1 || interval < item_stats->min_interval_ms)
        {
            item_stats->min_interval_ms = interval;
        }

        if (interval > item_stats->max_interval_ms)
        {
            item_stats->max_interval_ms = interval;
        }
    }

    item_stats->last_event_ms = current_time;
    item_stats->event_count++;

    // Update global statistics

    if (global_stats->event_count == 0)
    {
        global_stats->first_event_ms = current_time;
    }
    else
    {
        uint64_t interval = current_time - global_stats->last_event_ms;

        global_stats->total_interval_ms += interval;

        if (global_stats->event_count == 1 || interval < global_stats->min_interval_ms)
        {
            global_stats->min_interval_ms = interval;
        }

        if (interval > global_stats->max_interval_ms)
        {
            global_stats->max_interval_ms = interval;
        }
    }

    global_stats->last_event_ms = current_time;
    global_stats->event_count++;

    return TRUE;
}

//-----------------------------------------------------------------------------

void test_qpace_equal_frequencies (void)
{
    CapeErr err = cape_err_new();
    
    QPace self = qpace_new (100);

    QPaceTestItem item_stats[QPACE_TEST_ITEM_COUNT] = {0};
    QPaceTestStats global_stats = {0};

    QPaceTestContext contexts[QPACE_TEST_ITEM_COUNT] = {0};

    uint32_t min_count = UINT32_MAX;
    uint32_t max_count = 0;
    uint64_t total_events = 0;

    TEST_ASSERT_NOT_NULL (self);

    for (uint32_t i = 0; i < QPACE_TEST_ITEM_COUNT; i++)
    {
        contexts[i].item = &item_stats[i];
        contexts[i].global = &global_stats;

        QPaceItem item = qpace_add (
            self,
            QPACE_TEST_WINDOW_MS,
            &contexts[i],
            qpace_test__on_event
        );

        TEST_ASSERT_NOT_NULL (item);
    }

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Starting: %u items, window %u ms, runtime %u ms",
        QPACE_TEST_ITEM_COUNT,
        QPACE_TEST_WINDOW_MS,
        QPACE_TEST_RUNTIME_MS
    );

    uint64_t start_time = cape_time_msec ();

    qpace_start_d (self, err);

    cape_thread_sleep (QPACE_TEST_RUNTIME_MS);

    qpace_stop (self);

    uint64_t runtime = cape_time_msec () - start_time;

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Finished after %" PRIu64 " ms",
        runtime
    );

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Item | Events | Min ms | Avg ms | Max ms"
    );

    for (uint32_t i = 0; i < QPACE_TEST_ITEM_COUNT; i++)
    {
        QPaceTestItem* stats = &item_stats[i];

        uint32_t count = stats->event_count;
        uint64_t avg_interval = 0;

        if (count > 1)
        {
            avg_interval = stats->total_interval_ms / (count - 1);
        }

        if (count < min_count)
        {
            min_count = count;
        }

        if (count > max_count)
        {
            max_count = count;
        }

        total_events += count;

        cape_log_fmt (
            CAPE_LL_INFO,
            "QPACE",
            "Test",
            "%4u | %6u | %6" PRIu64 " | %6" PRIu64 " | %6" PRIu64,
            i,
            count,
            stats->min_interval_ms,
            avg_interval,
            stats->max_interval_ms
        );
    }

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Total events: %" PRIu64 ", min/item: %u, max/item: %u, difference: %u",
        total_events,
        min_count,
        max_count,
        max_count - min_count
    );

    // Global event timing

    uint64_t global_avg_interval = 0;

    if (global_stats.event_count > 1)
    {
        global_avg_interval = global_stats.total_interval_ms /
            (global_stats.event_count - 1);
    }

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Global event timing"
    );

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Events: %" PRIu64 ", Min: %" PRIu64 " ms, Avg: %" PRIu64 " ms, Max: %" PRIu64 " ms",
        global_stats.event_count,
        global_stats.min_interval_ms,
        global_avg_interval,
        global_stats.max_interval_ms
    );

    uint64_t expected_interval =
        QPACE_TEST_WINDOW_MS / QPACE_TEST_ITEM_COUNT;

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Expected global interval: %" PRIu64 " ms",
        expected_interval
    );

    TEST_ASSERT_TRUE (total_events > 0);

    TEST_ASSERT_TRUE_MESSAGE (
        (max_count - min_count) <= 2,
        "Event distribution between pace items is unbalanced"
    );

    qpace_del (&self);
    
    cape_err_del (&err);
}

//-----------------------------------------------------------------------------

void test_qpace_different_frequencies (void)
{
    static const number_t windows[] = {
        500,
        1000,
        2000,
        3000,
        5000
    };

    static const uint32_t expected_counts[] = {
        120,
        60,
        30,
        20,
        12
    };

    const uint32_t item_count = sizeof (windows) / sizeof (windows[0]);

    CapeErr err = cape_err_new ();
    
    QPace self = qpace_new (100);

    QPaceTestItem item_stats[5] = {0};
    QPaceTestStats global_stats = {0};

    QPaceTestContext contexts[5] = {0};

    uint64_t total_events = 0;

    TEST_ASSERT_NOT_NULL (self);

    for (uint32_t i = 0; i < item_count; i++)
    {
        contexts[i].item = &item_stats[i];
        contexts[i].global = &global_stats;

        QPaceItem item = qpace_add (
            self,
            windows[i],
            &contexts[i],
            qpace_test__on_event
        );

        TEST_ASSERT_NOT_NULL (item);
    }

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Starting: different frequencies"
    );

    uint64_t start_time = cape_time_msec ();

    qpace_start_d (self, err);

    cape_thread_sleep (QPACE_TEST_RUNTIME_MS);

    qpace_stop (self);

    uint64_t runtime = cape_time_msec () - start_time;

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Finished after %" PRIu64 " ms",
        runtime
    );

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Item | Window | Events | Expected | Min ms | Avg ms | Max ms"
    );

    for (uint32_t i = 0; i < item_count; i++)
    {
        QPaceTestItem* stats = &item_stats[i];

        uint32_t count = stats->event_count;
        uint64_t avg_interval = 0;

        if (count > 1)
        {
            avg_interval = stats->total_interval_ms / (count - 1);
        }

        total_events += count;

        cape_log_fmt (
            CAPE_LL_INFO,
            "QPACE",
            "Test",
            "%4u | %6" PRIu64 " | %6u | %8u | %6" PRIu64 " | %6" PRIu64 " | %6" PRIu64,
            i,
            (uint64_t) windows[i],
            count,
            expected_counts[i],
            stats->min_interval_ms,
            avg_interval,
            stats->max_interval_ms
        );
    }

    // Global event timing

    uint64_t global_avg_interval = 0;

    if (global_stats.event_count > 1)
    {
        global_avg_interval = global_stats.total_interval_ms /
            (global_stats.event_count - 1);
    }

    cape_log_msg (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Global event timing"
    );

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Events: %" PRIu64 ", Min: %" PRIu64 " ms, Avg: %" PRIu64 " ms, Max: %" PRIu64 " ms",
        global_stats.event_count,
        global_stats.min_interval_ms,
        global_avg_interval,
        global_stats.max_interval_ms
    );

    // Calculate expected global interval.

    uint64_t expected_global_interval = 1000000000ULL /
        (1000000000ULL / 500 +
         1000000000ULL / 1000 +
         1000000000ULL / 2000 +
         1000000000ULL / 3000 +
         1000000000ULL / 5000);

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Expected global interval: %" PRIu64 " ms",
        expected_global_interval
    );

    cape_log_fmt (
        CAPE_LL_INFO,
        "QPACE",
        "Test",
        "Total events: %" PRIu64,
        total_events
    );

    TEST_ASSERT_TRUE (total_events > 0);

    // Check individual frequencies with a tolerance of 2 events.
    for (uint32_t i = 0; i < item_count; i++)
    {
        uint32_t count = item_stats[i].event_count;

        TEST_ASSERT_TRUE_MESSAGE (
            count + 2 >= expected_counts[i] &&
            count <= expected_counts[i] + 2,
            "Item event count differs from expected frequency"
        );
    }

    qpace_del (&self);
    cape_err_del (&err);
}

#include "qpace_blocks.h"

// cape includes
#include <sys/cape_log.h>
#include <sys/cape_err.h>
#include <sys/cape_thread.h>

// unity
#include <unity.h>

// c includes
#include <stdio.h>
#include <string.h>

//-----------------------------------------------------------------------------

#define TEST_CONTEXT_KEY          "integration"
#define TEST_MAX_ELEMENTS         4
#define TEST_ELEMENT_COUNT        20

#define TEST_MAX_BLOCKS           8

#define TEST_RUNTIME_MS           250
#define TEST_FAIRNESS_RUNTIME_MS  5000

//-----------------------------------------------------------------------------

struct QPaceBlocksTestBlock_s
{
    QPaceBlocksBlock block;

    number_t events;
    number_t last_event_index;
    number_t max_gap;
};

//-----------------------------------------------------------------------------

struct QPaceBlocksIntegration_s
{
    number_t context_add;
    number_t context_remove;

    number_t block_add;
    number_t block_event;
    number_t block_remove;

    number_t element_move;
    number_t invalid_move;

    number_t invalid_event_data;
    number_t repeated_event;

    number_t block_count;
    number_t event_index;

    struct QPaceBlocksTestBlock_s block_stats[TEST_MAX_BLOCKS];

    QPaceBlocksBlock last_event_block;
};

//-----------------------------------------------------------------------------

static QPace qpace = NULL;
static QPaceBlocks blocks = NULL;
static CapeErr err = NULL;

static struct QPaceBlocksIntegration_s stats;

//-----------------------------------------------------------------------------

static struct QPaceBlocksTestBlock_s* qpace_blocks_test__find_block (
    QPaceBlocksBlock block
)
{
    number_t i;

    for (i = 0; i < stats.block_count; i++)
    {
        if (stats.block_stats[i].block == block)
        {
            return &stats.block_stats[i];
        }
    }

    return NULL;
}

//-----------------------------------------------------------------------------

static void* __STDCALL qpace_blocks_test__on_context_event (QPaceBlocksContext context, void* user_ptr, QPACE_EVENT type, void* data)
{
    struct QPaceBlocksIntegration_s* self = user_ptr;

    switch (type)
    {
        case QPACE_EVENT_ADD:
        {
            self->context_add++;
            return NULL;
        }

        case QPACE_EVENT_REMOVE:
        {
            self->context_remove++;
            return NULL;
        }

        default:
        {
            return data;
        }
    }
}

//-----------------------------------------------------------------------------

static void* __STDCALL qpace_blocks_test__on_block_event (
    QPaceBlocksBlock block,
    void* user_ptr,
    QPACE_EVENT type,
    void* block_data
)
{
    struct QPaceBlocksIntegration_s* self = user_ptr;

    switch (type)
    {
        case QPACE_EVENT_ADD:
        {
            struct QPaceBlocksTestBlock_s* block_stats;

            self->block_add++;

            if (self->block_count >= TEST_MAX_BLOCKS)
            {
                self->invalid_event_data++;
                return NULL;
            }

            block_stats = &self->block_stats[self->block_count++];

            memset (block_stats, 0, sizeof (*block_stats));

            block_stats->block = block;

            // The returned pointer is forwarded with every scheduler event.
            return block_stats;
        }

        case QPACE_EVENT_EVENT:
        {
            struct QPaceBlocksTestBlock_s* block_stats = block_data;

            self->block_event++;

            if (!block_stats || block_stats->block != block)
            {
                self->invalid_event_data++;
                return block_data;
            }

            block_stats->events++;

            self->event_index++;

            if (block_stats->last_event_index)
            {
                number_t gap =
                    self->event_index - block_stats->last_event_index;

                if (gap > block_stats->max_gap)
                {
                    block_stats->max_gap = gap;
                }
            }

            block_stats->last_event_index = self->event_index;

            if (self->last_event_block == block)
            {
                self->repeated_event++;
            }

            self->last_event_block = block;

            return block_data;
        }

        case QPACE_EVENT_REMOVE:
        {
            self->block_remove++;
            return NULL;
        }

        default:
        {
            return block_data;
        }
    }
}

//-----------------------------------------------------------------------------

static void __STDCALL qpace_blocks_test__on_element_event (
    QPaceBlocksBlock source,
    QPaceBlocksBlock target,
    void* user_ptr,
    QPACE_EVENT type,
    const CapeString data_key
)
{
    struct QPaceBlocksIntegration_s* self = user_ptr;

    if (type != QPACE_EVENT_MOVE)
    {
        self->invalid_move++;
        return;
    }

    if (!source || !target || source == target || !data_key)
    {
        self->invalid_move++;
        return;
    }

    self->element_move++;
}

//-----------------------------------------------------------------------------

void setUp (void)
{
    memset (&stats, 0, sizeof (stats));

    err = cape_err_new ();

    qpace = qpace_new (10);
    blocks = qpace_blocks_new (qpace, TEST_MAX_ELEMENTS, 10);

    qpace_blocks_cb (
        blocks,
        &stats,
        qpace_blocks_test__on_context_event,
        qpace_blocks_test__on_block_event,
        qpace_blocks_test__on_element_event
    );
}

//-----------------------------------------------------------------------------

void tearDown (void)
{
    if (qpace)
    {
        qpace_stop (qpace);
    }

    qpace_blocks_del (&blocks);
    qpace_del (&qpace);

    cape_err_del (&err);
}

//-----------------------------------------------------------------------------

static void qpace_blocks_test__add_elements (void)
{
    number_t i;
    char data_key[32];

    for (i = 0; i < TEST_ELEMENT_COUNT; i++)
    {
        snprintf (
            data_key,
            sizeof (data_key),
            "element-%03u",
            (unsigned int)i
        );

        qpace_blocks_add (blocks, TEST_CONTEXT_KEY, data_key);
    }
}

//-----------------------------------------------------------------------------

static void qpace_blocks_test__remove_elements (void)
{
    number_t i;
    char data_key[32];

    for (i = 0; i < TEST_ELEMENT_COUNT; i++)
    {
        snprintf (
            data_key,
            sizeof (data_key),
            "element-%03u",
            (unsigned int)i
        );

        qpace_blocks_rm (blocks, TEST_CONTEXT_KEY, data_key);
    }
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_integration (void)
{
    qpace_blocks_test__add_elements ();

    printf (
        "After add: context_add=%u, block_add=%u, element_move=%u\n",
        (unsigned int)stats.context_add,
        (unsigned int)stats.block_add,
        (unsigned int)stats.element_move
    );

    TEST_ASSERT_EQUAL_UINT (1, stats.context_add);
    TEST_ASSERT_GREATER_THAN (1, stats.block_add);
    TEST_ASSERT_GREATER_THAN (0, stats.element_move);
    TEST_ASSERT_EQUAL_UINT (0, stats.invalid_move);

    TEST_ASSERT_EQUAL_INT (
        CAPE_ERR_NONE,
        qpace_start_d (qpace, err)
    );

    cape_thread_sleep (TEST_RUNTIME_MS);

    qpace_stop (qpace);

    printf (
        "After scheduler: block_event=%u, block_remove=%u\n",
        (unsigned int)stats.block_event,
        (unsigned int)stats.block_remove
    );

    TEST_ASSERT_GREATER_THAN (0, stats.block_event);

    qpace_blocks_test__remove_elements ();
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_scheduler_fairness (void)
{
    number_t i;
    number_t min_events = UINT32_MAX;
    number_t max_events = 0;
    number_t total_events = 0;
    number_t max_allowed_gap;

    qpace_blocks_test__add_elements ();

    TEST_ASSERT_EQUAL_UINT (1, stats.context_add);
    TEST_ASSERT_EQUAL_UINT (5, stats.block_add);
    TEST_ASSERT_EQUAL_UINT (5, stats.block_count);

    TEST_ASSERT_EQUAL_INT (
        CAPE_ERR_NONE,
        qpace_start_d (qpace, err)
    );

    cape_thread_sleep (TEST_FAIRNESS_RUNTIME_MS);

    qpace_stop (qpace);

    printf ("\nQPaceBlocks scheduler fairness:\n");
    printf ("  Runtime:       %u ms\n", (unsigned int)TEST_FAIRNESS_RUNTIME_MS);
    printf ("  Blocks:        %u\n", (unsigned int)stats.block_count);
    printf ("  Total events:  %u\n", (unsigned int)stats.event_index);
    printf ("  Repeated:      %u\n", (unsigned int)stats.repeated_event);

    TEST_ASSERT_EQUAL_UINT (0, stats.invalid_event_data);
    TEST_ASSERT_GREATER_THAN (0, stats.event_index);

    for (i = 0; i < stats.block_count; i++)
    {
        struct QPaceBlocksTestBlock_s* block_stats =
            &stats.block_stats[i];

        printf (
            "  Block %u: events=%u, max_gap=%u\n",
            (unsigned int)i,
            (unsigned int)block_stats->events,
            (unsigned int)block_stats->max_gap
        );

        TEST_ASSERT_GREATER_THAN (0, block_stats->events);

        total_events += block_stats->events;

        if (block_stats->events < min_events)
        {
            min_events = block_stats->events;
        }

        if (block_stats->events > max_events)
        {
            max_events = block_stats->events;
        }
    }

    TEST_ASSERT_EQUAL_UINT (stats.event_index, total_events);

    // Event counts should not differ by more than 20 percent.
    TEST_ASSERT_TRUE (
        (max_events - min_events) <= (max_events / 5 + 1)
    );

    // Each block should receive another event within a bounded
    // number of scheduler callbacks.
    max_allowed_gap = stats.block_count * 3;

    for (i = 0; i < stats.block_count; i++)
    {
        TEST_ASSERT_TRUE (
            stats.block_stats[i].max_gap <= max_allowed_gap
        );
    }

    qpace_blocks_test__remove_elements ();
}

//-----------------------------------------------------------------------------

int main (void)
{
    UNITY_BEGIN ();

    RUN_TEST (test_qpace_blocks_integration);
    RUN_TEST (test_qpace_blocks_scheduler_fairness);

    return UNITY_END ();
}


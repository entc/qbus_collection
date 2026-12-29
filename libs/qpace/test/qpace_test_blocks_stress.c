#include "qpace_blocks.h"

// cape includes
#include <sys/cape_types.h>
#include <sys/cape_time.h>

// c includes
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// unity
#include <unity.h>

//-----------------------------------------------------------------------------

#define STRESS_MAX_ELEMENTS             100

#define STRESS_LARGE_ELEMENT_COUNT      50000
#define STRESS_LARGE_REMOVE_COUNT       20000
#define STRESS_LARGE_EXTRA_COUNT        10000

#define STRESS_POOL_SIZE                5000
#define STRESS_OPERATION_COUNT          30000

//-----------------------------------------------------------------------------

struct QPaceBlocksStressState_s
{
    number_t context_add;
    number_t context_remove;

    number_t block_add;
    number_t block_remove;

    number_t invalid_context_data;
    number_t invalid_block_data;

}; typedef struct QPaceBlocksStressState_s QPaceBlocksStressState;

//-----------------------------------------------------------------------------

static QPaceBlocksStressState g_state;
static QPaceBlocks g_blocks = NULL;
static CapeStopTimer g_timer = NULL;
static CapeStopTimer g_phase_timer = NULL;

//-----------------------------------------------------------------------------

static void* __STDCALL qpace_blocks_stress__on_context_event (QPaceBlocksContext context, void* user_ptr, QPACE_EVENT type, void* data)
{
    QPaceBlocksStressState* state = (QPaceBlocksStressState*)user_ptr;

    switch (type)
    {
    case QPACE_EVENT_ADD:

        state->context_add++;

        return state;

    case QPACE_EVENT_REMOVE:

        state->context_remove++;

        if (data != state)
        {
            state->invalid_context_data++;
        }

        break;

    default:
        break;
    }

    return NULL;
}

//-----------------------------------------------------------------------------

static void* __STDCALL qpace_blocks_stress__on_block_event (
    QPaceBlocksBlock block,
    void* user_ptr,
    QPACE_EVENT type,
    void* data
)
{
    QPaceBlocksStressState* state = (QPaceBlocksStressState*)user_ptr;

    switch (type)
    {
    case QPACE_EVENT_ADD:

        state->block_add++;

        return block;

    case QPACE_EVENT_REMOVE:

        state->block_remove++;

        if (data != block)
        {
            state->invalid_block_data++;
        }

        break;

    default:
        break;
    }

    return NULL;
}

//-----------------------------------------------------------------------------

static number_t qpace_blocks_stress__required_blocks (number_t element_count)
{
    return element_count / STRESS_MAX_ELEMENTS
        + ((element_count % STRESS_MAX_ELEMENTS) ? 1 : 0);
}

//-----------------------------------------------------------------------------

static uint32_t qpace_blocks_stress__random_next (uint32_t* state)
{
    uint32_t value = *state;

    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;

    *state = value;

    return value;
}

//-----------------------------------------------------------------------------

static void qpace_blocks_stress__make_key (
    char* buffer,
    size_t buffer_size,
    number_t index
)
{
    snprintf (buffer, buffer_size, "%08lu", (unsigned long)index);
}

//-----------------------------------------------------------------------------

static void qpace_blocks_stress__check_block_count (number_t element_count)
{
    TEST_ASSERT_EQUAL (
        qpace_blocks_stress__required_blocks (element_count),
        g_state.block_add - g_state.block_remove
    );
}

//-----------------------------------------------------------------------------

static void qpace_blocks_stress__phase_start (void)
{
    g_phase_timer = cape_stoptimer_new ();

    cape_stoptimer_start (g_phase_timer);
}

//-----------------------------------------------------------------------------

static void qpace_blocks_stress__phase_end (const CapeString name)
{
    cape_stoptimer_stop (g_phase_timer);

    printf (
        "  %-36s %.2f ms\n",
        name,
        cape_stoptimer_get (g_phase_timer)
    );

    cape_stoptimer_del (&g_phase_timer);
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_stress_large (void)
{
    char key[32];

    number_t remaining;

    // Phase 1: Add a large number of elements.

    qpace_blocks_stress__phase_start ();

    for (number_t i = 0; i < STRESS_LARGE_ELEMENT_COUNT; i++)
    {
        qpace_blocks_stress__make_key (key, sizeof (key), i);
        qpace_blocks_add (g_blocks, "stress", key);
    }

    qpace_blocks_stress__phase_end ("Add 50000 elements");

    qpace_blocks_stress__check_block_count (
        STRESS_LARGE_ELEMENT_COUNT
    );

    // Phase 2: Remove a deterministic pseudo-random subset.

    qpace_blocks_stress__phase_start ();

    for (number_t i = 0; i < STRESS_LARGE_REMOVE_COUNT; i++)
    {
        number_t index = (i * 7919) % STRESS_LARGE_ELEMENT_COUNT;

        qpace_blocks_stress__make_key (key, sizeof (key), index);
        qpace_blocks_rm (g_blocks, "stress", key);
    }

    qpace_blocks_stress__phase_end ("Remove 20000 elements");

    remaining =
        STRESS_LARGE_ELEMENT_COUNT - STRESS_LARGE_REMOVE_COUNT;

    qpace_blocks_stress__check_block_count (remaining);

    // Phase 3: Add another set of elements.

    qpace_blocks_stress__phase_start ();

    for (number_t i = 0; i < STRESS_LARGE_EXTRA_COUNT; i++)
    {
        number_t index = STRESS_LARGE_ELEMENT_COUNT + i;

        qpace_blocks_stress__make_key (key, sizeof (key), index);
        qpace_blocks_add (g_blocks, "stress", key);
    }

    qpace_blocks_stress__phase_end ("Add 10000 additional elements");

    remaining += STRESS_LARGE_EXTRA_COUNT;

    qpace_blocks_stress__check_block_count (remaining);

    // Phase 4: Remove the remaining original elements.
    // The first STRESS_LARGE_REMOVE_COUNT permutation entries
    // have already been removed.

    qpace_blocks_stress__phase_start ();

    for (number_t i = STRESS_LARGE_REMOVE_COUNT;
         i < STRESS_LARGE_ELEMENT_COUNT;
         i++)
    {
        number_t index = (i * 7919) % STRESS_LARGE_ELEMENT_COUNT;

        qpace_blocks_stress__make_key (key, sizeof (key), index);
        qpace_blocks_rm (g_blocks, "stress", key);
    }

    // Remove the additional elements.

    for (number_t i = 0; i < STRESS_LARGE_EXTRA_COUNT; i++)
    {
        number_t index = STRESS_LARGE_ELEMENT_COUNT + i;

        qpace_blocks_stress__make_key (key, sizeof (key), index);
        qpace_blocks_rm (g_blocks, "stress", key);
    }

    qpace_blocks_stress__phase_end ("Remove remaining 40000 elements");

    qpace_blocks_stress__check_block_count (0);
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_stress_random (void)
{
    int active[STRESS_POOL_SIZE] = {0};

    number_t active_count = 0;

    uint32_t random_state = 0x12345678;

    char key[32];

    // Perform deterministic random add/remove operations.

    for (number_t i = 0; i < STRESS_OPERATION_COUNT; i++)
    {
        number_t index =
            qpace_blocks_stress__random_next (&random_state)
            % STRESS_POOL_SIZE;

        qpace_blocks_stress__make_key (key, sizeof (key), index);

        if (active[index])
        {
            qpace_blocks_rm (g_blocks, "random", key);

            active[index] = 0;
            active_count--;
        }
        else
        {
            qpace_blocks_add (g_blocks, "random", key);

            active[index] = 1;
            active_count++;
        }

        // Check the expected number of blocks periodically.

        if ((i + 1) % 1000 == 0)
        {
            qpace_blocks_stress__check_block_count (active_count);
        }
    }

    // Remove all remaining elements.

    for (number_t i = 0; i < STRESS_POOL_SIZE; i++)
    {
        if (active[i])
        {
            qpace_blocks_stress__make_key (key, sizeof (key), i);

            qpace_blocks_rm (g_blocks, "random", key);

            active[i] = 0;
            active_count--;
        }
    }

    TEST_ASSERT_EQUAL (0, active_count);

    qpace_blocks_stress__check_block_count (0);
}

//-----------------------------------------------------------------------------

void setUp (void)
{
    memset (&g_state, 0, sizeof (g_state));

    g_blocks = qpace_blocks_new (NULL, STRESS_MAX_ELEMENTS, 10);

    qpace_blocks_cb (
        g_blocks,
        &g_state,
        qpace_blocks_stress__on_context_event,
        qpace_blocks_stress__on_block_event,
        NULL
    );

    g_timer = cape_stoptimer_new ();
    cape_stoptimer_start (g_timer);
}

//-----------------------------------------------------------------------------

void tearDown (void)
{
    // Stop and report the total test execution time.

    cape_stoptimer_stop (g_timer);

    printf (
        "QPaceBlocks stress test total: %.2f ms\n",
        cape_stoptimer_get (g_timer)
    );

    cape_stoptimer_del (&g_timer);

    // Release all blocks and contexts.

    qpace_blocks_del (&g_blocks);

    // Verify callback lifecycle.

    TEST_ASSERT_EQUAL (g_state.context_add, g_state.context_remove);
    TEST_ASSERT_EQUAL (g_state.block_add, g_state.block_remove);

    TEST_ASSERT_EQUAL_UINT (0, g_state.invalid_context_data);
    TEST_ASSERT_EQUAL_UINT (0, g_state.invalid_block_data);
}

//-----------------------------------------------------------------------------

int main (void)
{
    UNITY_BEGIN ();

    RUN_TEST (test_qpace_blocks_stress_large);
    RUN_TEST (test_qpace_blocks_stress_random);

    return UNITY_END ();
}

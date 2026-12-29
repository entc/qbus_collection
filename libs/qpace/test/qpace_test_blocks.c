#include "qpace_blocks.h"

#include <unity.h>

#include <stdio.h>
#include <string.h>

//-----------------------------------------------------------------------------

typedef struct QPaceBlocksTestState_s
{
    int context_add;
    int context_remove;

    int block_add;
    int block_remove;

    int block_event;

} QPaceBlocksTestState;

//-----------------------------------------------------------------------------

static QPaceBlocks g_blocks = NULL;
static QPaceBlocksTestState g_state;

//-----------------------------------------------------------------------------

static void* __STDCALL qpace_blocks_test__on_context_event (QPaceBlocksContext context, void* user_ptr, QPACE_EVENT type, void* data)
{
    QPaceBlocksTestState* state = user_ptr;

    switch (type)
    {
        case QPACE_EVENT_ADD:
        {
            state->context_add++;

            TEST_ASSERT_NULL (data);

            return user_ptr;
        }

        case QPACE_EVENT_REMOVE:
        {
            state->context_remove++;

            TEST_ASSERT_EQUAL_PTR (user_ptr, data);

            return NULL;
        }

        default:
        {
            break;
        }
    }

    return NULL;
}

//-----------------------------------------------------------------------------

static void* __STDCALL qpace_blocks_test__on_block_event (
    QPaceBlocksBlock block,
    void* user_ptr,
    QPACE_EVENT type,
    void* data
)
{
    QPaceBlocksTestState* state = user_ptr;

    TEST_ASSERT_NOT_NULL (block);

    switch (type)
    {
        case QPACE_EVENT_ADD:
        {
            state->block_add++;

            TEST_ASSERT_NULL (data);

            return user_ptr;
        }

        case QPACE_EVENT_REMOVE:
        {
            state->block_remove++;

            TEST_ASSERT_EQUAL_PTR (user_ptr, data);

            return NULL;
        }

        case QPACE_EVENT_EVENT:
        {
            state->block_event++;

            return NULL;
        }

        default:
        {
            break;
        }
    }

    return NULL;
}

//-----------------------------------------------------------------------------

void setUp (void)
{
    memset (&g_state, 0, sizeof (g_state));

    g_blocks = qpace_blocks_new (NULL, 100, 10);

    qpace_blocks_cb (
        g_blocks,
        &g_state,
        qpace_blocks_test__on_context_event,
        qpace_blocks_test__on_block_event,
        NULL
    );
}

//-----------------------------------------------------------------------------

void tearDown (void)
{
    qpace_blocks_del (&g_blocks);
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_create_delete (void)
{
    TEST_ASSERT_NOT_NULL (g_blocks);

    // No context is created until the first element is added.
    TEST_ASSERT_EQUAL_INT (0, g_state.context_add);
    TEST_ASSERT_EQUAL_INT (0, g_state.context_remove);

    TEST_ASSERT_EQUAL_INT (0, g_state.block_add);
    TEST_ASSERT_EQUAL_INT (0, g_state.block_remove);
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_add_remove (void)
{
    qpace_blocks_add (g_blocks, "context", "element-1");

    TEST_ASSERT_EQUAL_INT (1, g_state.context_add);
    TEST_ASSERT_EQUAL_INT (1, g_state.block_add);

    qpace_blocks_add (g_blocks, "context", "element-2");

    // Both elements belong to the same context and block.
    TEST_ASSERT_EQUAL_INT (1, g_state.context_add);
    TEST_ASSERT_EQUAL_INT (1, g_state.block_add);

    qpace_blocks_rm (g_blocks, "context", "element-1");

    // The block still contains one element.
    TEST_ASSERT_EQUAL_INT (0, g_state.block_remove);

    qpace_blocks_rm (g_blocks, "context", "element-2");

    // The now-empty block is removed.
    TEST_ASSERT_EQUAL_INT (1, g_state.block_remove);

    qpace_blocks_del (&g_blocks);

    TEST_ASSERT_EQUAL_INT (1, g_state.context_remove);
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_add_duplicate (void)
{
    qpace_blocks_add (g_blocks, "context", "element-1");

    TEST_ASSERT_EQUAL_INT (1, g_state.context_add);
    TEST_ASSERT_EQUAL_INT (1, g_state.block_add);

    // A duplicate key must not create another element.
    qpace_blocks_add (g_blocks, "context", "element-1");

    TEST_ASSERT_EQUAL_INT (1, g_state.context_add);
    TEST_ASSERT_EQUAL_INT (1, g_state.block_add);

    // The original element can still be removed.
    qpace_blocks_rm (g_blocks, "context", "element-1");

    TEST_ASSERT_EQUAL_INT (1, g_state.block_remove);

    // Removing the same key again must not remove anything else.
    qpace_blocks_rm (g_blocks, "context", "element-1");

    TEST_ASSERT_EQUAL_INT (1, g_state.block_remove);
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_remove_unknown_key (void)
{
    qpace_blocks_add (g_blocks, "context", "element-1");

    qpace_blocks_rm (g_blocks, "context", "unknown");

    TEST_ASSERT_EQUAL_INT (1, g_state.context_add);
    TEST_ASSERT_EQUAL_INT (1, g_state.block_add);

    TEST_ASSERT_EQUAL_INT (0, g_state.block_remove);

    // The original element must still be present.
    qpace_blocks_rm (g_blocks, "context", "element-1");

    TEST_ASSERT_EQUAL_INT (1, g_state.block_remove);
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_multiple_contexts (void)
{
    qpace_blocks_add (g_blocks, "context-1", "element-1");
    qpace_blocks_add (g_blocks, "context-2", "element-1");

    TEST_ASSERT_EQUAL_INT (2, g_state.context_add);
    TEST_ASSERT_EQUAL_INT (2, g_state.block_add);

    // Removing an element from one context must not affect the other.
    qpace_blocks_rm (g_blocks, "context-1", "element-1");

    TEST_ASSERT_EQUAL_INT (1, g_state.block_remove);

    // The second context still owns its block.
    TEST_ASSERT_EQUAL_INT (2, g_state.block_add);

    qpace_blocks_del (&g_blocks);

    TEST_ASSERT_EQUAL_INT (2, g_state.context_remove);
    TEST_ASSERT_EQUAL_INT (2, g_state.block_remove);
}

//-----------------------------------------------------------------------------

static void test_qpace_blocks_compact (void)
{
    int i;
    char key[32];

    // Fill the structure with enough elements to create three blocks.
    for (i = 0; i < 201; i++)
    {
        snprintf (key, sizeof (key), "element-%03d", i);

        qpace_blocks_add (g_blocks, "context", key);
    }

    TEST_ASSERT_EQUAL_INT (1, g_state.context_add);

    // max_elements is 100, so 201 elements require three blocks.
    TEST_ASSERT_EQUAL_INT (3, g_state.block_add);
    TEST_ASSERT_EQUAL_INT (0, g_state.block_remove);

    // Remove 101 elements.
    // The required block count decreases from three to one.
    for (i = 0; i < 101; i++)
    {
        snprintf (key, sizeof (key), "element-%03d", i);

        qpace_blocks_rm (g_blocks, "context", key);
    }

    // Compaction should have reduced the block count to one.
    TEST_ASSERT_EQUAL_INT (3, g_state.block_add);
    TEST_ASSERT_EQUAL_INT (2, g_state.block_remove);

    // The remaining block is removed when the context is destroyed.
    qpace_blocks_del (&g_blocks);

    TEST_ASSERT_EQUAL_INT (3, g_state.block_remove);
    TEST_ASSERT_EQUAL_INT (1, g_state.context_remove);
}

//-----------------------------------------------------------------------------

int main (void)
{
    UNITY_BEGIN ();

    RUN_TEST (test_qpace_blocks_create_delete);
    RUN_TEST (test_qpace_blocks_add_remove);
    RUN_TEST (test_qpace_blocks_add_duplicate);
    RUN_TEST (test_qpace_blocks_remove_unknown_key);
    RUN_TEST (test_qpace_blocks_multiple_contexts);
    RUN_TEST (test_qpace_blocks_compact);

    return UNITY_END ();
}

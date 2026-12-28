#ifndef QPACE_BLOCKS_H
#define QPACE_BLOCKS_H 1

#include "qpace.h"
#include "qpace_item.h"

// cape includes
#include <sys/cape_types.h>
#include <sys/cape_err.h>

//-----------------------------------------------------------------------------

struct QPaceBlocksElement_s; typedef struct QPaceBlocksElement_s* QPaceBlocksElement;

struct QPaceBlocksContext_s; typedef struct QPaceBlocksContext_s* QPaceBlocksContext;

__CAPE_LIBEX     void*                 qpace_blocks_context_data     (QPaceBlocksContext);

__CAPE_LIBEX     const CapeString      qpace_blocks_context_key      (QPaceBlocksContext);

//-----------------------------------------------------------------------------

struct QPaceBlocksBlock_s; typedef struct QPaceBlocksBlock_s* QPaceBlocksBlock;

__CAPE_LIBEX     void*                 qpace_blocks_block_data       (QPaceBlocksBlock);

__CAPE_LIBEX     QPaceBlocksContext    qpace_blocks_block_context    (QPaceBlocksBlock);

//-----------------------------------------------------------------------------

struct QPaceBlocks_s; typedef struct QPaceBlocks_s* QPaceBlocks;

                                       /* constructor: create a new instance of the qpace_item class */
__CAPE_LIBEX     QPaceBlocks           qpace_blocks_new              (QPace, number_t max_elements, number_t window_ms);

                                       /* cleans and frees all memory */
__CAPE_LIBEX     void                  qpace_blocks_del              (QPaceBlocks*);

//-----------------------------------------------------------------------------

__CAPE_LIBEX     void                  qpace_blocks_add              (QPaceBlocks, const CapeString context_key, const CapeString data_key);

__CAPE_LIBEX     void                  qpace_blocks_rm               (QPaceBlocks, const CapeString context_key, const CapeString data_key);

//-----------------------------------------------------------------------------

typedef void*    (__STDCALL *fct_qpace_blocks__on_context_event)     (QPaceBlocksContext, void* user_ptr, QPACE_EVENT type, void* data);
typedef void     (__STDCALL *fct_qpace_blocks__on_element_event)     (QPaceBlocksBlock source, QPaceBlocksBlock target, void* user_ptr, QPACE_EVENT type, const CapeString data_key);
typedef void*    (__STDCALL *fct_qpace_blocks__on_block_event)       (QPaceBlocksBlock block, void* user_ptr, QPACE_EVENT type, void* block_data);

__CAPE_LIBEX     void                  qpace_blocks_cb               (QPaceBlocks, void* user_ptr, fct_qpace_blocks__on_context_event, fct_qpace_blocks__on_block_event, fct_qpace_blocks__on_element_event);

//-----------------------------------------------------------------------------

#endif

#include "adbl_tools.h"

// cape includes
#include <sys/cape_log.h>
#include <fmt/cape_json.h>

//-----------------------------------------------------------------------------

struct AdblSync_s
{
    CapeString table;
    CapeString column_id;
    CapeString column_unique;

    int use_node;
    
    CapeMap map_source;
    CapeUdc res_current;
    CapeMap map_current;
    number_t tmp_last_id;
    
    void* user_ptr;
    fct_adbl_sync_values on_prepare_values;
    fct_adbl_sync_update on_update;
    fct_adbl_sync_insert on_insert;
    fct_adbl_sync_delete on_delete;
    
    CapeUdc params_list;                   // reference
    AdblTrx trx;                           // reference
    
    number_t count_insert;
    number_t count_update;
    number_t count_delete;
};

//-----------------------------------------------------------------------------

AdblSync adbl_sync_new (const CapeString table, const CapeString id_column, const CapeString unique_column, void* user_ptr, fct_adbl_sync_values on_values, fct_adbl_sync_update on_update, fct_adbl_sync_insert on_insert, fct_adbl_sync_delete on_delete)
{
    AdblSync self = CAPE_NEW (struct AdblSync_s);
    
    self->table = cape_str_cp (table);
    self->column_id = cape_str_cp (id_column ? id_column : "id");
    self->column_unique = cape_str_cp (unique_column);
    
    self->use_node = FALSE;
    
    self->map_source = NULL;
    self->res_current = NULL;
    self->map_current = NULL;
    self->tmp_last_id = -1;
    
    self->user_ptr = user_ptr;
    self->on_prepare_values = on_values;
    
    self->on_update = on_update;
    self->on_insert = on_insert;
    self->on_delete = on_delete;

    self->params_list = NULL;
    self->trx = NULL;
    
    return self;
}

//-----------------------------------------------------------------------------

void adbl_sync_del (AdblSync* p_self)
{
    if ((p_self != NULL) && (*p_self != NULL))
    {
        AdblSync self = *p_self;
      
        cape_map_del (&(self->map_current));
        cape_udc_del (&(self->res_current));
        cape_map_del (&(self->map_source));

        cape_str_del (&(self->column_id));
        cape_str_del (&(self->column_unique));
        cape_str_del (&(self->table));
      
        CAPE_DEL(p_self, struct AdblSync_s);
    }
}

//-----------------------------------------------------------------------------

static void adbl_sync__reset_counter (AdblSync self)
{
    self->count_insert = 0;
    self->count_update = 0;
    self->count_delete = 0;
}

//-----------------------------------------------------------------------------

static int adbl_sync__update (AdblSync self, CapeUdc item_current, CapeUdc item_save, CapeErr err)
{
    int res;
    
    CapeUdc params = cape_udc_cp (item_current);
    CapeUdc values = self->params_list ? cape_udc_cp (self->params_list) : cape_udc_new (CAPE_UDC_LIST, NULL);

    if (self->on_prepare_values)
    {
        res = self->on_prepare_values (self->user_ptr, values, item_save, err);
        if (res)
        {
            goto cleanup_exit;
        }
    }
    
    res = adbl_trx_update (self->trx, self->table, &params, &values, err);
    if (res)
    {
        goto cleanup_exit;
    }
    
    if (self->on_update)
    {
        res = self->on_update (self->user_ptr, self->trx, cape_udc_get_n (item_current, self->column_id, 0), item_save, err);
        if (res)
        {
            goto cleanup_exit;
        }
    }

    self->count_update++;
    res = CAPE_ERR_NONE;

cleanup_exit:
    
    cape_udc_del (&values);
    cape_udc_del (&params);
    return res;
}

//-----------------------------------------------------------------------------

static int adbl_sync__insert (AdblSync self, CapeUdc item_save, CapeErr err)
{
    int res;

    number_t id;
    
    // local objects
    CapeUdc values = self->params_list ? cape_udc_cp (self->params_list) : cape_udc_new (CAPE_UDC_LIST, NULL);
    
    if (self->column_unique && self->use_node)
    {
        cape_udc_add_s_cp (values, self->column_unique, cape_udc_name (item_save));
    }

    if (self->on_prepare_values)
    {
        res = self->on_prepare_values (self->user_ptr, values, item_save, err);
        if (res)
        {
            goto cleanup_exit;
        }
    }

    // execute query
    id = adbl_trx_insert (self->trx, self->table, &values, err);
    if (id == 0)
    {
        res = cape_err_code (err);
        goto cleanup_exit;
    }
    
    if (self->on_insert)
    {
        res = self->on_insert (self->user_ptr, self->trx, id, item_save, err);
        if (res)
        {
            goto cleanup_exit;
        }
    }
    
    self->count_insert++;
    res = CAPE_ERR_NONE;

cleanup_exit:
    
    cape_udc_del (&values);
    return res;
}

//-----------------------------------------------------------------------------

static int adbl_sync__delete (AdblSync self, CapeUdc item_current, CapeErr err)
{
    int res;

    number_t column_id = cape_udc_get_n (item_current, self->column_id, 0);
    
    // run the callback before delete
    if (self->on_delete)
    {
        res = self->on_delete (self->user_ptr, self->trx, column_id, err);
        if (res)
        {
            goto cleanup_exit;
        }
    }

    // delete row
    {
        CapeUdc params = cape_udc_new (CAPE_UDC_NODE, NULL);

        cape_udc_add_n (params, self->column_id, column_id);

        res = adbl_trx_delete (self->trx, self->table, &params, err);
    }
    
    self->count_delete++;
    
cleanup_exit:
    
    return res;
}

//-----------------------------------------------------------------------------

/*
static int adbl_sync__sync (AdblSync self, AdblTrx trx, CapeUdc list_current, CapeUdc list_save, CapeUdc params_list, CapeErr err)
{
    int res;
    
    // local objects
    CapeUdcCursor* cursor_current = cape_udc_cursor_new (list_current, CAPE_DIRECTION_FORW);
    CapeUdcCursor* cursor_save = cape_udc_cursor_new (list_save, CAPE_DIRECTION_FORW);

    // lists for actions outside the while loop
    CapeList list_insert = cape_list_new (NULL);
    CapeList list_delete = cape_list_new (NULL);
    
    CapeListCursor* cursor_insert = NULL;
    CapeListCursor* cursor_delete = NULL;

    // run update
    while (TRUE)
    {
        int r1 = cape_udc_cursor_next (cursor_current);
        int r2 = cape_udc_cursor_next (cursor_save);

        if (r1)
        {
            if (r2)
            {
                cape_log_msg (CAPE_LL_TRACE, "ADBL", "sync list", "update database item");

                res = adbl_sync_list__update (self, trx, cursor_current->item, cursor_save->item, params_list, err);
                if (res)
                {
                    goto cleanup_exit;
                }
            }
            else
            {
                cape_list_push_back (list_delete, cursor_current->item);
            }
        }
        else
        {
            if (r2)
            {
                cape_list_push_back (list_insert, cursor_save->item);
            }
            else
            {
                break;
            }
        }
    }
    
    // insert new items
    cursor_insert = cape_list_cursor_new (list_insert, CAPE_DIRECTION_FORW);

    while (cape_list_cursor_next (cursor_insert))
    {
        cape_log_msg (CAPE_LL_TRACE, "ADBL", "sync list", "insert database item");

        res = adbl_sync_list__insert (self, trx, cape_list_node_data (cursor_insert->node), params_list, err);
        if (res)
        {
            goto cleanup_exit;
        }
    }
    
    // delete items
    cursor_delete = cape_list_cursor_new (list_delete, CAPE_DIRECTION_FORW);

    while (cape_list_cursor_next (cursor_delete))
    {
        cape_log_msg (CAPE_LL_TRACE, "ADBL", "sync list", "delete database item");

        res = adbl_sync_list__delete (self, trx, cape_list_node_data (cursor_delete->node), err);
        if (res)
        {
            goto cleanup_exit;
        }
    }

    res = CAPE_ERR_NONE;

cleanup_exit:
    
    cape_list_cursor_del (&cursor_insert);
    cape_list_cursor_del (&cursor_delete);

    cape_list_del (&list_insert);
    cape_list_del (&list_delete);

    cape_udc_cursor_del (&cursor_save);
    cape_udc_cursor_del (&cursor_current);
    
    return res;
}
*/
//-----------------------------------------------------------------------------

static void __STDCALL adbl_sync__current_map__on_del (void* key, void* val)
{
    {
        CapeString h = key; cape_str_del (&h);
    }
}

//-----------------------------------------------------------------------------

static CapeMap adbl_sync__create_map__n (AdblSync self, int use_tmp_id, CapeUdc list)
{
    CapeMap ret = cape_map_new (cape_map__compare__n, NULL, NULL);

    // local objects
    CapeUdcCursor* cursor = cape_udc_cursor_new (list, CAPE_DIRECTION_FORW);

    while (cape_udc_cursor_next (cursor))
    {
        CapeMapNode n;
        number_t unique_value = cape_udc_get_n (cursor->item, self->column_id, 0);
        
        if (0 == unique_value)
        {
            if (use_tmp_id)
            {
                unique_value = --self->tmp_last_id;
            }
            else
            {
                cape_log_msg (CAPE_LL_WARN, "ADBL", "sync", "column id is 0");

                // wrong value
                continue;
            }
        }
        
        n = cape_map_find (ret, (void*)unique_value);
            
        if (n)
        {
            cape_log_fmt (CAPE_LL_WARN, "ADBL", "sync", "column id is NOT unique = (%lu)", unique_value);

            // value is not unique
            continue;
        }
        
        cape_map_insert (ret, (void*)unique_value, cursor->item);
    }
    
    cape_udc_cursor_del (&cursor);
    return ret;
}

//-----------------------------------------------------------------------------

static void adbl_sync__create_current_map (AdblSync self)
{
    cape_map_del (&(self->map_current));
    
    if (self->column_unique)
    {
        self->map_current = cape_map_new (cape_map__compare__s, adbl_sync__current_map__on_del, NULL);

        {
            CapeUdcCursor* cursor = cape_udc_cursor_new (self->res_current, CAPE_DIRECTION_FORW);

            while (cape_udc_cursor_next (cursor))
            {
                CapeMapNode n;
                const CapeString unique_value = cape_udc_get_s (cursor->item, self->column_unique, NULL);
                
                if (NULL == unique_value)
                {
                    cape_log_msg (CAPE_LL_WARN, "ADBL", "sync", "{current} column unique has NO value (ignore item)");

                    // wrong value
                    continue;
                }
                
                n = cape_map_find (self->map_current, (void*)unique_value);
                    
                if (n)
                {
                    cape_log_msg (CAPE_LL_WARN, "ADBL", "sync", "{current} column unique is NOT unique (ignore item)");

                    // value is not unique
                    continue;
                }
                
                cape_map_insert (self->map_current, (void*)cape_str_cp (unique_value), cursor->item);
            }
            
            cape_udc_cursor_del (&cursor);
        }
    }
    else
    {
        self->map_current = adbl_sync__create_map__n (self, FALSE, self->res_current);
    }
}

//-----------------------------------------------------------------------------

static int adbl_sync__fetch (AdblSync self, CapeErr err)
{
    int res;

    // local objects
    CapeUdc query_results = NULL;

    if (self->params_list)
    {
        CapeString h = cape_json_to_s (self->params_list);
        
        cape_log_fmt (CAPE_LL_TRACE, "ADBL", "sync list", "fetch current items (%s) by: %s", self->table, h);
        
        cape_str_del (&h);
    }
    
    // fetch current entries
    {
        CapeUdc values = cape_udc_new (CAPE_UDC_NODE, NULL);

        cape_udc_add_n      (values, self->column_id            , 0);

        if (self->column_unique)
        {
            // return values
            cape_udc_add_s_cp   (values, self->column_unique            , NULL);
        }

        if (self->params_list)
        {
            CapeUdc params = cape_udc_cp (self->params_list);

            // execute the query
            query_results = adbl_trx_query (self->trx, self->table, &params, &values, err);
            if (query_results == NULL)
            {
                res = cape_err_code (err);
                goto cleanup_exit;
            }
        }
        else
        {
            // execute the query
            query_results = adbl_trx_query (self->trx, self->table, NULL, &values, err);
            if (query_results == NULL)
            {
                res = cape_err_code (err);
                goto cleanup_exit;
            }
        }
    }

    cape_udc_replace_mv (&(self->res_current), &query_results);
    res = CAPE_ERR_NONE;

cleanup_exit:
    
    cape_udc_del (&query_results);
    return res;
}

//-----------------------------------------------------------------------------

static void adbl_sync__create_source_map (AdblSync self, CapeUdc source)
{
    cape_map_del (&(self->map_source));
    
    if (self->use_node)
    {
        self->map_source = cape_map_new (cape_map__compare__s, adbl_sync__current_map__on_del, NULL);
        
        {
            CapeUdcCursor* cursor = cape_udc_cursor_new (source, CAPE_DIRECTION_FORW);
            
            while (cape_udc_cursor_next (cursor))
            {
                CapeMapNode n;
                const CapeString key = cape_udc_name (cursor->item);

                if (NULL == key)
                {
                    cape_log_msg (CAPE_LL_WARN, "ADBL", "sync", "{source} column unique has NO value (ignore item)");

                    // wrong value
                    continue;
                }
                
                n = cape_map_find (self->map_source, (void*)key);
                    
                if (n)
                {
                    cape_log_msg (CAPE_LL_WARN, "ADBL", "sync", "{source} column unique is NOT unique (ignore item)");

                    // value is not unique
                    continue;
                }
                
                cape_map_insert (self->map_source, (void*)cape_str_cp (key), cursor->item);
            }

            cape_udc_cursor_del (&cursor);
        }
    }
    else
    {
        self->map_source = adbl_sync__create_map__n (self, TRUE, source);
    }
}

//-----------------------------------------------------------------------------

static int __STDCALL adbl_sync__compare__on_delete (void* user_ptr, void* key, void* val, CapeErr err)
{
    return adbl_sync__delete ((AdblSync)user_ptr, (CapeUdc)val, err);
}

//-----------------------------------------------------------------------------

static int __STDCALL adbl_sync__compare__on_insert (void* user_ptr, void* key, void* val, CapeErr err)
{
    return adbl_sync__insert ((AdblSync)user_ptr, (CapeUdc)val, err);
}

//-----------------------------------------------------------------------------

static int __STDCALL adbl_sync__compare__on_match (void* user_ptr, void* key, void* val_original, void* val_current, CapeErr err)
{
    return adbl_sync__update ((AdblSync)user_ptr, (CapeUdc)val_current, (CapeUdc)val_original, err);
}

//-----------------------------------------------------------------------------

static int adbl_sync__process (AdblSync self, CapeUdc source, CapeErr err)
{
    int res;

    // create a map to store all unique ids
    adbl_sync__create_source_map (self, source);

    res = adbl_sync__fetch (self, err);
    if (res)
    {
        return res;
    }
    
    // create a map to store all unique ids
    adbl_sync__create_current_map (self);

    cape_log_fmt (CAPE_LL_TRACE, "ADBL", "sync list", "current items found: db = (%lu), map = (%lu), save items = (%lu), map = (%lu)", cape_udc_size (self->res_current), cape_map_size (self->map_current), cape_udc_size (source), cape_map_size (self->map_source));
    
    adbl_sync__reset_counter (self);
    
    res = cape_map_compare (self->map_source, self->map_current, self, adbl_sync__compare__on_match, adbl_sync__compare__on_insert, adbl_sync__compare__on_delete, err);
    if (res)
    {
        return res;
    }

    cape_log_fmt (CAPE_LL_TRACE, "ADBL", "sync list", "database operations: update = (%lu), insert = (%lu), delete = (%lu)", self->count_update, self->count_insert, self->count_delete);

    return CAPE_ERR_NONE;
}

//-----------------------------------------------------------------------------

int adbl_sync_run (AdblSync self, AdblTrx trx, CapeUdc source, CapeUdc params_list, CapeErr err)
{
    int res;
        
    switch (cape_udc_type (source))
    {
        case CAPE_UDC_LIST:
        {
            self->trx = trx;
            self->params_list = params_list;
            
            self->use_node = FALSE;
            
            res = adbl_sync__process (self, source, err);
            break;
        }
        case CAPE_UDC_NODE:
        {
            self->trx = trx;
            self->params_list = params_list;

            self->use_node = TRUE;

            res = adbl_sync__process (self, source, err);
            break;
        }
        default:
        {
            res = cape_err_set (err, CAPE_ERR_WRONG_VALUE, "ERR.INVALID_SOURCE");
            break;
        }
    }
    
    return res;
}

//-----------------------------------------------------------------------------


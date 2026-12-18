#ifndef __ADBL_HPP__H
#define __ADBL_HPP__H 1

#include "adbl.h"
#include "adbl_tools.h"
#include "hpp/cape_sys.hpp"
#include "hpp/cape_stc.hpp"

#include <stdexcept>
#include <functional>
#include <utility>

namespace adbl {

    enum class SyncType
    {
        Values,
        Update,
        Insert,
        Delete
    };

  class Session
  {

  public:

    //-----------------------------------------------------------------------------

    Session () : m_ctx (NULL), m_session (NULL)
    {
    }

    //-----------------------------------------------------------------------------

    ~Session ()
    {
      if (m_session)
      {
        adbl_session_close (&m_session);
      }

      if (m_ctx)
      {
        adbl_ctx_del (&m_ctx);
      }
    }

    //-----------------------------------------------------------------------------

    int init (CapeErr err)
    {
      // create a new database context
      m_ctx = adbl_ctx_new ("adbl", "adbl2_mysql", err);
      if (m_ctx == NULL)
      {
        return cape_err_code (err);
      }

      // connect to database
      m_session = adbl_session_open_file (m_ctx, "adbl_default.json", err);
      if (m_session == NULL)
      {
        return cape_err_code (err);
      }

      return CAPE_ERR_NONE;
    }

    //-----------------------------------------------------------------------------

    int init_ex (const CapeString backend, CapeErr err)
    {
      // create a new database context
      m_ctx = adbl_ctx_new ("adbl", backend, err);
      if (m_ctx == NULL)
      {
        return cape_err_code (err);
      }

      // connect to database
      m_session = adbl_session_open_file (m_ctx, "adbl_default.json", err);
      if (m_session == NULL)
      {
        return cape_err_code (err);
      }

      return CAPE_ERR_NONE;
    }

    //-----------------------------------------------------------------------------

    cape::Udc query (const char* table, cape::Udc& values)
    {
      cape::ErrHolder errh;

      if (NULL == m_session)
      {
        throw std::runtime_error ("ADBL-session was not initialized");
      }

      // transfer ownership
      CapeUdc c_values = values.release ();

      // execute the query
      CapeUdc h = adbl_session_query (m_session, table, NULL, &c_values, errh.err);
      if (h == NULL)
      {
        throw std::runtime_error (errh.text());
      }

      cape::Udc query_results (&h);
      return query_results;
    }

    //-----------------------------------------------------------------------------

    cape::Udc query (const char* table, cape::Udc& params, cape::Udc& values)
    {
      cape::ErrHolder errh;

      if (NULL == m_session)
      {
        throw std::runtime_error ("ADBL-session was not initialized");
      }

      // transfer ownership
      CapeUdc c_params = params.release ();
      CapeUdc c_values = values.release ();

      // execute the query
      // execute the query
      CapeUdc h = adbl_session_query (m_session, table, &c_params, &c_values, errh.err);
      if (h == NULL)
      {
        throw std::runtime_error (errh.text());
      }

      cape::Udc query_results (&h);
      return query_results;
    }
    
    //-----------------------------------------------------------------------------
    
    cape::Udc query (const char* table, cape::Udc& values, number_t limit, number_t offset, const CapeString group_by, const CapeString order_by)
    {
      cape::ErrHolder errh;
      
      if (NULL == m_session)
      {
        throw std::runtime_error ("ADBL-session was not initialized");
      }
      
      // transfer ownership
      CapeUdc c_values = values.release ();

      CapeUdc h = adbl_session_query_ex (m_session, table, NULL, &c_values, limit, offset, group_by, order_by, errh.err);
      if (h == NULL)
      {
        throw std::runtime_error (errh.text());
      }
      
      cape::Udc query_results (&h);
      return query_results;
    }

    //-----------------------------------------------------------------------------

    AdblSession c_obj ()
    {
      return m_session;
    }

    //-----------------------------------------------------------------------------

  private:

    AdblCtx m_ctx;

    AdblSession m_session;

    friend class TransactionScope;

  };

  //-----------------------------------------------------------------------------------------------------

  // Callback-Funktionen vorab deklarieren
  static int __STDCALL sync_values (void*, CapeUdc, CapeUdc, CapeErr);
  static int __STDCALL sync_update (void*, AdblTrx, number_t, CapeUdc, CapeErr);
  static int __STDCALL sync_insert (void*, AdblTrx, number_t, CapeUdc, CapeErr);
  static int __STDCALL sync_delete (void*, AdblTrx, number_t, CapeErr);

  //-----------------------------------------------------------------------------------------------------

  class TransactionScope
  {
      using SyncCallback = std::function<void(SyncType type, TransactionScope& trx, number_t id, cape::Udc& values, cape::Udc& item)>;

  public:

      struct SyncContext
      {
          SyncCallback callback;
      };

  public:

    TransactionScope (AdblSession session)
    : m_session (session)
    , m_trx (NULL)
    , m_owned (true)
    {
    }

    //-----------------------------------------------------------------------------

    TransactionScope (Session& session)
    : m_session (session.m_session)
    , m_trx (NULL)
    , m_owned (true)
    {
    }

    //-----------------------------------------------------------------------------

    TransactionScope (AdblTrx trx)
    : m_session (NULL)
    , m_trx (trx)
    , m_owned (false)
    {
    }

    //-----------------------------------------------------------------------------

    virtual ~TransactionScope ()
    {
      if (m_trx && m_owned)
      {
        cape::ErrHolder errh;

        adbl_trx_rollback (&m_trx, errh.err);
      }
    }

    //-----------------------------------------------------------------------------

    void start ()
    {
      cape::ErrHolder errh;

      if (NULL == m_session)
      {
        throw std::runtime_error ("ADBL-session was not initialized");
      }

      m_trx = adbl_trx_new (m_session, errh.err);

      if (m_trx == NULL)
      {
        throw std::runtime_error (errh.text());
      }
    }

    //-----------------------------------------------------------------------------

    void commit ()
    {
      int res;
      cape::ErrHolder errh;

      res = adbl_trx_commit (&m_trx, errh.err);
      if (res)
      {
        throw std::runtime_error (errh.text());
      }
    }

    //-----------------------------------------------------------------------------

    cape::Udc query (const char* table, cape::Udc& values)
    {
      cape::ErrHolder errh;

      // transfer ownership
      CapeUdc c_values = values.release ();

      CapeUdc h = adbl_trx_query (m_trx, table, NULL, &c_values, errh.err);
      if (h == NULL)
      {
        throw std::runtime_error (errh.text());
      }

      // execute the query
      cape::Udc query_results (&h);
      return query_results;
    }

    //-----------------------------------------------------------------------------

    cape::Udc query (const char* table, cape::Udc& params, cape::Udc& values)
    {
      cape::ErrHolder errh;

      // transfer ownership
      CapeUdc c_params = params.release ();
      CapeUdc c_values = values.release ();

      CapeUdc h = adbl_trx_query (m_trx, table, &c_params, &c_values, errh.err);
      if (h == NULL)
      {
        throw std::runtime_error (errh.text());
      }

      // execute the query
      cape::Udc query_results (&h);
      return query_results;
    }

    //-----------------------------------------------------------------------------

    void update (const char* table, cape::Udc& values)
    {
      cape::ErrHolder errh;

      // transfer ownership
      CapeUdc c_values = values.release ();

      // execute database statement
      if (adbl_trx_update (m_trx, table, NULL, &c_values, errh.err))
      {
        throw std::runtime_error (errh.text());
      }
    }

    //-----------------------------------------------------------------------------

    void update (const char* table, cape::Udc& params, cape::Udc& values)
    {
      cape::ErrHolder errh;

      // transfer ownership
      CapeUdc c_params = params.release ();
      CapeUdc c_values = values.release ();

      // execute database statement
      if (adbl_trx_update (m_trx, table, &c_params, &c_values, errh.err))
      {
        throw std::runtime_error (errh.text());
      }
    }

    //-----------------------------------------------------------------------------

    void del (const char* table, cape::Udc& params)
    {
      cape::ErrHolder errh;

      // transfer ownership
      CapeUdc c_params = params.release ();

      if (adbl_trx_delete (m_trx, table, &c_params, errh.err))
      {
        throw std::runtime_error (errh.text());
      }
    }

    //-----------------------------------------------------------------------------

    number_t ins (const char* table, cape::Udc& values)
    {
      number_t inserted_id = 0;
      cape::ErrHolder errh;

      // transfer ownership
      CapeUdc c_values = values.release ();

      // execute database statement
      inserted_id = adbl_trx_insert (m_trx, table, &c_values, errh.err);
      if (inserted_id <= 0)
      {
        std::cout << errh.text() << std::endl;

        throw std::runtime_error (errh.text());
      }

      return inserted_id;
    }

    //-----------------------------------------------------------------------------

    number_t insert_or_update (const char* table, cape::Udc& params, cape::Udc& values)
    {
      number_t inserted_id = 0;
      cape::ErrHolder errh;

      // transfer ownership
      CapeUdc c_params = params.release ();
      CapeUdc c_values = values.release ();

      // execute database statement
      inserted_id = adbl_trx_inorup (m_trx, table, &c_params, &c_values, errh.err);
      if (inserted_id <= 0)
      {
        std::cout << errh.text() << std::endl;

        throw std::runtime_error (errh.text());
      }

      return inserted_id;
    }

    //-----------------------------------------------------------------------------

    number_t insert_or_update__noautoinc (const char* table, cape::Udc& params, cape::Udc& values, const char* column_id)
    {
      number_t inserted_id;
      cape::ErrHolder errh;

      {
        // clone
        CapeUdc c_params = params.clone ().release ();
        CapeUdc c_values = values.clone ().release ();

        // for sure set the column id
        cape_udc_put_n (c_values, column_id, 0);

        // execute the query
        cape::Udc query_results (adbl_trx_query (m_trx, table, &c_params, &c_values, errh.err));
        if (query_results.empty())
        {
          throw std::runtime_error (errh.text());
        }

        cape::Udc first_row = query_results.first();
        if (first_row.valid())
        {
          inserted_id = first_row[column_id];

          // transfer ownership
          CapeUdc c_params_upd = params.release ();
          CapeUdc c_values_upd = values.release ();

          // execute database statement
          if (adbl_trx_update (m_trx, table, &c_params_upd, &c_values_upd, errh.err))
          {
            throw std::runtime_error (errh.text());
          }
        }
        else
        {
          // transfer ownership
          CapeUdc c_values_ins = values.release ();
          CapeUdc c_params_ins = params.release ();

          cape_udc_merge_mv (c_values_ins, &c_params_ins);

          // execute database statement
          inserted_id = adbl_trx_insert (m_trx, table, &c_values_ins, errh.err);
          if (inserted_id <= 0)
          {
            std::cout << errh.text() << std::endl;

            throw std::runtime_error (errh.text());
          }
        }
      }

      return inserted_id;
    }

    //-----------------------------------------------------------------------------

    void sync (const char* table, const char* column_id, const char* column_unique, cape::Udc& source, SyncCallback callback)
    {
        int res;
        cape::ErrHolder errh;

        SyncContext ctx;
        ctx.callback = callback;

        AdblSync sync = adbl_sync_new (table, column_id, column_unique, &ctx, adbl::sync_values, adbl::sync_update, adbl::sync_insert, adbl::sync_delete);

        res = adbl_sync_run (sync, m_trx, source.obj(), NULL, errh.err);

        adbl_sync_del (&sync);

        if (res)
        {
            throw std::runtime_error (errh.text());
        }
    }

    //-----------------------------------------------------------------------------

    void sync (const char* table, const char* column_id, const char* column_unique, cape::Udc& source, cape::Udc& params, SyncCallback callback)
    {
        int res;
        cape::ErrHolder errh;

        SyncContext ctx;
        ctx.callback = callback;

        AdblSync sync = adbl_sync_new (table, column_id, column_unique, &ctx, adbl::sync_values, adbl::sync_update, adbl::sync_insert, adbl::sync_delete);

        res = adbl_sync_run (sync, m_trx, source.obj(), params.obj(), errh.err);

        adbl_sync_del (&sync);

        if (res)
        {
            throw std::runtime_error (errh.text());
        }
    }

    //-----------------------------------------------------------------------------

  protected:

    AdblSession m_session;    // reference

    AdblTrx m_trx;

    bool m_owned;

  };

  //-----------------------------------------------------------------------------------------------------

  static int __STDCALL sync_values (void* user_ptr, CapeUdc values, CapeUdc item, CapeErr err)
  {
      TransactionScope::SyncContext* ctx = static_cast<TransactionScope::SyncContext*>(user_ptr);

      try
      {
          cape::Udc values_wrapper (values);
          cape::Udc item_wrapper (item);

          TransactionScope ts ((AdblTrx)NULL);

          ctx->callback (SyncType::Values, ts, 0, values_wrapper, item_wrapper);

          return CAPE_ERR_NONE;
      }
      catch (cape::Exception& e)
      {
          return cape_err_set (err, e.code(), e.what());
      }
      catch (std::exception& e)
      {
          return cape_err_set (err, CAPE_ERR_RUNTIME, e.what());
      }
      catch (...)
      {
          return cape_err_set (err, CAPE_ERR_RUNTIME, "unknown");
      }
  }

  //-----------------------------------------------------------------------------------------------------

  static int __STDCALL sync_update (void* user_ptr, AdblTrx trx, number_t id, CapeUdc item, CapeErr err)
  {
      TransactionScope::SyncContext* ctx = static_cast<TransactionScope::SyncContext*>(user_ptr);

      try
      {
          cape::Udc values_wrapper;
          cape::Udc item_wrapper (item);

          TransactionScope ts ((AdblTrx)trx);

          ctx->callback (SyncType::Update, ts, id, values_wrapper, item_wrapper);

          return CAPE_ERR_NONE;
      }
      catch (cape::Exception& e)
      {
          return cape_err_set (err, e.code(), e.what());
      }
      catch (std::exception& e)
      {
          return cape_err_set (err, CAPE_ERR_RUNTIME, e.what());
      }
      catch (...)
      {
          return cape_err_set (err, CAPE_ERR_RUNTIME, "unknown");
      }
  }

  //-----------------------------------------------------------------------------------------------------

  static int __STDCALL sync_insert (void* user_ptr, AdblTrx trx, number_t id, CapeUdc item, CapeErr err)
  {
      TransactionScope::SyncContext* ctx = static_cast<TransactionScope::SyncContext*>(user_ptr);

      try
      {
          cape::Udc values_wrapper;
          cape::Udc item_wrapper (item);

          TransactionScope ts ((AdblTrx)trx);

          ctx->callback (SyncType::Insert, ts, id, values_wrapper, item_wrapper);

          return CAPE_ERR_NONE;
      }
      catch (cape::Exception& e)
      {
          return cape_err_set (err, e.code(), e.what());
      }
      catch (std::exception& e)
      {
          return cape_err_set (err, CAPE_ERR_RUNTIME, e.what());
      }
      catch (...)
      {
          return cape_err_set (err, CAPE_ERR_RUNTIME, "unknown");
      }
  }

  //-----------------------------------------------------------------------------------------------------

  static int __STDCALL sync_delete (void* user_ptr, AdblTrx trx, number_t id, CapeErr err)
  {
      TransactionScope::SyncContext* ctx = static_cast<TransactionScope::SyncContext*>(user_ptr);

      try
      {
          cape::Udc values_wrapper;
          cape::Udc item_wrapper;

          TransactionScope ts ((AdblTrx)trx);

          ctx->callback (SyncType::Delete, ts, id, values_wrapper, item_wrapper);

          return CAPE_ERR_NONE;
      }
      catch (cape::Exception& e)
      {
          return cape_err_set (err, e.code(), e.what());
      }
      catch (std::exception& e)
      {
          return cape_err_set (err, CAPE_ERR_RUNTIME, e.what());
      }
      catch (...)
      {
          return cape_err_set (err, CAPE_ERR_RUNTIME, "unknown");
      }
  }

  //-----------------------------------------------------------------------------------------------------
}

#endif


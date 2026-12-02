#include "cape_log.h"

// cape includes
#include "sys/cape_types.h"
#include "sys/cape_file.h"
#include "sys/cape_time.h"
#include "stc/cape_str.h"
#include "sys/cape_socket.h"
#include "sys/cape_net.h"

const void* CAPE_LOG_OUT_FD = NULL;
static CapeLogLevel g_log_level = CAPE_LL_TRACE;

// for udp sending
void* g_log_udp_handle = NULL;
struct addrinfo* g_sockaddr = NULL;

//-----------------------------------------------------------------------------

static const char* msg_matrix[7] = { "___", "FAT", "ERR", "WRN", "INF", "DBG", "TRA" };

#if defined(CAPE_USE_FREERTOS)


#elif defined(__LINUX_OS) || defined(__BSD_OS)

#include <sys/time.h>
#include <time.h>
#include <stdarg.h>
#include <stdio.h>
  
  static const char* clr_matrix[7] = { "0", "0;31", "1;31", "1;33", "0;32", "0;34", "0;30" };

#elif defined(__WINDOWS_OS)

#include <windows.h>

  static WORD clr_matrix[11] = {
  0,
  FOREGROUND_RED | FOREGROUND_INTENSITY,
  FOREGROUND_RED | FOREGROUND_INTENSITY,
  FOREGROUND_RED | FOREGROUND_BLUE | FOREGROUND_INTENSITY,
  FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_RED | FOREGROUND_INTENSITY,
  FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_RED,
  FOREGROUND_GREEN | FOREGROUND_BLUE
  };

#endif


#if defined _WIN64 || defined _WIN32


#else


#endif

//-----------------------------------------------------------------------------

void cape_log_set_level (CapeLogLevel log_level)
{
  g_log_level = log_level;
}

//-----------------------------------------------------------------------------

void cape_log_enable_syslog (const CapeString host, number_t port)
{
  // local objects
  CapeErr err = cape_err_new ();
  
  // cleanup old address
  cape_net__resolve_del (&g_sockaddr);

  // this will resolve the incoming host & port
  g_sockaddr = cape_net__resolve_os (host, (int)port, FALSE, err);
  if (NULL == g_sockaddr)
  {
    cape_log_fmt (CAPE_LL_ERROR, "CAPE", "log", "can't create UDP client: %s", cape_err_text (err));
    goto claenup_and_exit;
  }
  
  // this will create a new socket
  g_log_udp_handle = cape_sock__udp__clt_new (err);
  if (NULL == g_sockaddr)
  {
    cape_log_fmt (CAPE_LL_ERROR, "CAPE", "log", "can't create UDP client: %s", cape_err_text (err));
    goto claenup_and_exit;

  }

  cape_log_fmt (CAPE_LL_DEBUG, "CAPE", "log", "log into syslog: %s:%lu", host, port);
  
claenup_and_exit:
  
  cape_err_del (&err);
}

//-----------------------------------------------------------------------------

void cape_log_disable_syslog (void)
{
    cape_net__resolve_del (&g_sockaddr);

    if (g_log_udp_handle)
    {
        cape_sock__close (cape_mv (&g_log_udp_handle));
    }
}

//-----------------------------------------------------------------------------

CapeLogLevel cape_log_level_from_s (const char* log_level_as_text, CapeLogLevel alt)
{
  CapeLogLevel ret = alt;
  
  if (log_level_as_text)
  {
    if (cape_str_compare (log_level_as_text, "fatal"))
    {
      ret = CAPE_LL_FATAL;
    }
    else if (cape_str_compare (log_level_as_text, "error"))
    {
      ret = CAPE_LL_ERROR;
    }
    else if (cape_str_compare (log_level_as_text, "warn"))
    {
      ret = CAPE_LL_WARN;
    }
    else if (cape_str_compare (log_level_as_text, "info"))
    {
      ret = CAPE_LL_INFO;
    }
    else if (cape_str_compare (log_level_as_text, "debug"))
    {
      ret = CAPE_LL_DEBUG;
    }
    else if (cape_str_compare (log_level_as_text, "trace"))
    {
      ret = CAPE_LL_TRACE;
    }
  }
  
  return ret;
}

//-----------------------------------------------------------------------------

static int cape_log__correct_len (int len)
{
    if (len < 0)
    {
        return 0;
    }
    else if ((size_t) len >= CAPE_STACK__MAX_BUFFER_SIZE)
    {
        return CAPE_STACK__MAX_BUFFER_SIZE - 1;
    }
    
    return len;
}

//-----------------------------------------------------------------------------

void cape_log_msg (CapeLogLevel lvl, const char* unit, const char* method, const char* msg)
{
    char buffer [CAPE_STACK__MAX_BUFFER_SIZE];
    int len;
    
    if ((lvl > g_log_level) || (lvl > CAPE_LL_TRACE))
    {
        return;
    }
    
#if defined(CAPE_USE_FREERTOS)

    CapeDatetime dt;
    cape_datetime_utc (&dt);

    if (msg)
    {
        len = snprintf (buffer, sizeof(buffer), "%04i%02i%02i-%02i:%02i:%02i.%03i|%s|%8s|%-20s| %s", dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.sec, dt.msec, msg_matrix[lvl], unit, method, msg);
    }
    else
    {
        len = snprintf (buffer, sizeof(buffer), "%-12s %s|%-8s]", method, msg_matrix[lvl], unit);
    }

    // correct len and buffer termination
    len = cape_log__correct_len (len);
    buffer[len] = '\0';

    printf ("%s\n", buffer);
        
#elif defined(__LINUX_OS) || defined(__BSD_OS)

    CapeDatetime dt;
    cape_datetime_utc (&dt);
    
    if (msg)
    {
        len = snprintf (buffer, sizeof(buffer), "%04i%02i%02i-%02i:%02i:%02i.%03i|%s|%8s|%-20s| %s", dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.sec, dt.msec, msg_matrix[lvl], unit, method, msg);
    }
    else
    {
        len = snprintf (buffer, sizeof(buffer), "%-12s %s|%-8s]", method, msg_matrix[lvl], unit);
    }

    // correct len and buffer termination
    len = cape_log__correct_len (len);
    buffer[len] = '\0';
    
    if (CAPE_LOG_OUT_FD)
    {
        cape_fs_writeln_msg (CAPE_LOG_OUT_FD, buffer, len);
    }
    else if (lvl == CAPE_LL_TRACE)
    {
        printf("%s\n", buffer);
    }
    else
    {
        printf("\033[%sm%s\033[0m\n", clr_matrix[lvl], buffer);
    }

#elif defined(__WINDOWS_OS)

    len = _snprintf_s (buffer, sizeof(buffer), sizeof(buffer) - 1, "%-12s %s|%-8s] %s", method, msg_matrix[lvl], unit, msg);

    // correct len and buffer termination
    len = cape_log__correct_len (len);
    buffer[len] = '\0';

    {
        CONSOLE_SCREEN_BUFFER_INFO info;
        // get the console handle
        HANDLE hStdout = GetStdHandle (STD_OUTPUT_HANDLE);
        // remember the original background color
        GetConsoleScreenBufferInfo (hStdout, &info);
        // do some fancy stuff
        SetConsoleTextAttribute (hStdout, clr_matrix[lvl]);
        
        printf("%s\n", buffer);
        
        SetConsoleTextAttribute (hStdout, info.wAttributes);
    }

#endif

    if (g_log_udp_handle)
    {
        CapeStream s = cape_stream_new ();
        CapeErr err = cape_err_new_ex (FALSE);   // disable logging of errors
        
        cape_stream_append_buf (s, buffer, len);
            
        cape_sock__udp__send_to_nr (g_log_udp_handle, s, g_sockaddr, err);
        
        cape_stream_del (&s);
        cape_err_del (&err);
    }
}

//-----------------------------------------------------------------------------

void cape_log_line (CapeLogLevel lvl, const char* unit, const char* method, const char* header)
{
    char buffer[80];
    
    // calculate some values
    number_t width = sizeof(buffer) - 1;
    number_t header_len = header ? cape_str_size(header) : 0;
    number_t max_header_len = width - 8;

    memset(buffer, '-', width);
    
    if (header_len > 0)
    {
        if (header_len > max_header_len)
        {
            header_len = max_header_len;

            // truncate header and append ellipsis
            memcpy(buffer + 4, header, header_len - 3);
            memcpy(buffer + header_len + 1, "...", 3);
        }
        else
        {
            number_t padding = (width - header_len) / 2;

            buffer[padding] = ' ';
            memcpy(buffer + padding + 1, header, header_len);
            buffer[padding + header_len + 1] = ' ';
        }
    }

    buffer[width] = '\0';

    cape_log_msg (lvl, unit, method, buffer);
}

//-----------------------------------------------------------------------------

void cape_log_line_fmt (CapeLogLevel lvl, const char* unit, const char* method, const char* format, ...)
{
    char buffer [CAPE_STACK__MAX_BUFFER_SIZE];
    int len;

    va_list ptr;

    if ((lvl > g_log_level) || (lvl > CAPE_LL_TRACE))
    {
        return;
    }

    va_start(ptr, format);

#ifdef _WIN32
    len = vsnprintf_s (buffer, CAPE_STACK__MAX_BUFFER_SIZE, CAPE_STACK__MAX_BUFFER_SIZE - 1, format, ptr);
#else
    len = vsnprintf (buffer, CAPE_STACK__MAX_BUFFER_SIZE, format, ptr);
#endif

    va_end(ptr);

    // correct len and buffer termination
    len = cape_log__correct_len (len);
    buffer[len] = '\0';

    cape_log_line (lvl, unit, method, buffer);
}

//-----------------------------------------------------------------------------

void cape_log_fmt (CapeLogLevel lvl, const char* unit, const char* method, const char* format, ...)
{
    char buffer [CAPE_STACK__MAX_BUFFER_SIZE];
    int len;

    va_list ptr;
    
    if ((lvl > g_log_level) || (lvl > CAPE_LL_TRACE))
    {
      return;
    }

    va_start(ptr, format);

#ifdef _WIN32
    len = vsnprintf_s (buffer, CAPE_STACK__MAX_BUFFER_SIZE, CAPE_STACK__MAX_BUFFER_SIZE - 1, format, ptr);
#else
    len = vsnprintf (buffer, CAPE_STACK__MAX_BUFFER_SIZE, format, ptr);
#endif
  
    va_end(ptr);

    // correct len and buffer termination
    len = cape_log__correct_len (len);
    buffer[len] = '\0';

    cape_log_msg (lvl, unit, method, buffer);
}

//-----------------------------------------------------------------------------

void cape_log_err (CapeLogLevel lvl, const char* unit, const char* method, const char* format, ...)
{
    char buffer [CAPE_STACK__MAX_BUFFER_SIZE];
    int len;

    va_list ptr;
    
    // gather the last known OS error
    CapeString last_os_error = NULL;

    if ((lvl > g_log_level) || (lvl > CAPE_LL_TRACE))
    {
        return;
    }

    // gather the last OS system error message
    last_os_error = cape_err_os_last_text ();
    
    va_start (ptr, format);

#ifdef _WIN32
    len = vsnprintf_s (buffer, CAPE_STACK__MAX_BUFFER_SIZE, CAPE_STACK__MAX_BUFFER_SIZE - 1, format, ptr);
#else
    len = vsnprintf (buffer, CAPE_STACK__MAX_BUFFER_SIZE, format, ptr);
#endif

    va_end (ptr);

    // correct len and buffer termination
    len = cape_log__correct_len (len);
    buffer[len] = '\0';

    if (last_os_error)
    {
        if (len < (CAPE_STACK__MAX_BUFFER_SIZE - 1))
        {
            int append_len; 
            
            append_len = snprintf (buffer + len, CAPE_STACK__MAX_BUFFER_SIZE - len, ": %s", last_os_error);
            
            if (append_len > 0)
            {
                // correct len and buffer termination
                len = cape_log__correct_len (len + append_len);
                buffer[len] = '\0';
            }
        }
    }

    cape_log_msg (lvl, unit, method, buffer);

    cape_str_del (&last_os_error);
}

//-----------------------------------------------------------------------------

void cape_log_err_code (CapeLogLevel lvl, const char* unit, const char* method, int error_code, const char* format, ...)
{
    char buffer [CAPE_STACK__MAX_BUFFER_SIZE];
    int len;

    va_list ptr;
    
    // gather the last known OS error
    CapeString last_os_error = NULL;

    if ((lvl > g_log_level) || (lvl > CAPE_LL_TRACE))
    {
        return;
    }

    // gather the last OS system error message
    last_os_error = cape_err_os_errcode (error_code);
    
    va_start (ptr, format);

#ifdef _WIN32
    len = vsnprintf_s (buffer, CAPE_STACK__MAX_BUFFER_SIZE, CAPE_STACK__MAX_BUFFER_SIZE - 1, format, ptr);
#else
    len = vsnprintf (buffer, CAPE_STACK__MAX_BUFFER_SIZE, format, ptr);
#endif

    va_end (ptr);

    // correct len and buffer termination
    len = cape_log__correct_len (len);
    buffer[len] = '\0';

    if (last_os_error)
    {
        if (len < (CAPE_STACK__MAX_BUFFER_SIZE - 1))
        {
            int append_len;
            
            append_len = snprintf (buffer + len, CAPE_STACK__MAX_BUFFER_SIZE - len, ": %s", last_os_error);
            
            if (append_len > 0)
            {
                // correct len and buffer termination
                len = cape_log__correct_len (len + append_len);
                buffer[len] = '\0';
            }
        }
    }

    cape_log_msg (lvl, unit, method, buffer);

    cape_str_del (&last_os_error);
}

//-----------------------------------------------------------------------------

struct CapeFileLog_s
{
  CapeFileHandle fh;
};

//-----------------------------------------------------------------------------

int cape_log_get_file (CapeFileLog self, const char* filepath, CapeErr err)
{
  int res;
  CapeString path = NULL;
  
  const CapeString log_file = cape_fs_split (filepath, &path);
  
  if (path)
  {
    res = cape_fs_path_create (path, NULL, err);

    // finally merge the path
    self->fh = cape_fh_new (path, log_file);

    cape_str_del (&path);
  }
  else
  {
    res = cape_err_set (err, CAPE_ERR_RUNTIME, "can't split filepath");
  }
      
  return res;
}

//-----------------------------------------------------------------------------

CapeFileLog cape_log_new (const char* filepath)
{
  int res = CAPE_ERR_NONE;
  
  CapeErr err = cape_err_new ();
  
  CapeFileLog self = CAPE_NEW (struct CapeFileLog_s);
  
  self->fh = NULL;
  
  res = cape_log_get_file (self, filepath, err);
  if (res)
  {
    goto exit_and_cleanup;
  }
  
  res = cape_fh_open (self->fh, O_CREAT | O_APPEND | O_WRONLY, err);
  if (res)
  {
    goto exit_and_cleanup;
  }
  
  CAPE_LOG_OUT_FD = cape_fh_fd (self->fh);
  
  //cape_log_fmt (CAPE_LL_TRACE, "CAPE", "log new", "use log file: %s", self->file);
    
exit_and_cleanup:

  cape_err_del (&err);

  if (res)
  {
    cape_log_msg (CAPE_LL_ERROR, "CAPE", "log new", cape_err_text(err));
    
    cape_log_del (&self);
  }
  
  return self;
}

//-----------------------------------------------------------------------------

void cape_log_del (CapeFileLog* p_self)
{
  if (*p_self)
  {
    CapeFileLog self = *p_self;
    
    cape_fh_del (&(self->fh));
    
    CAPE_DEL (p_self, struct CapeFileLog_s);
  }
}

//-----------------------------------------------------------------------------

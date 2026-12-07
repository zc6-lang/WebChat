#pragma once

#include <muduo/base/Logging.h>

// 简单日志宏，封装 muduo LOG
#define WC_TRACE LOG_TRACE
#define WC_DEBUG LOG_DEBUG
#define WC_INFO  LOG_INFO
#define WC_WARN  LOG_WARN
#define WC_ERROR LOG_ERROR
#define WC_FATAL LOG_FATAL

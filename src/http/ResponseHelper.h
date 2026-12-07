#pragma once

#include <string>
#include <muduo/net/http/HttpResponse.h>

namespace webchat {

struct HttpResponseHelper {
    static void json(muduo::net::HttpResponse* resp,
                     int httpStatus, int code, const std::string& msg,
                     const std::string& dataJson = "null");
};

} // namespace webchat

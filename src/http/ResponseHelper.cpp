#include "http/ResponseHelper.h"
#include "http/HttpServer.h"

#include <muduo/net/http/HttpResponse.h>

namespace webchat {

void HttpResponseHelper::json(muduo::net::HttpResponse* resp,
                               int httpStatus, int code, const std::string& msg,
                               const std::string& dataJson) {
    resp->setStatusCode(static_cast<muduo::net::HttpResponse::HttpStatusCode>(httpStatus));
    resp->setContentType("application/json; charset=utf-8");
    JsonResp r;
    r.code = code;
    r.msg = msg;
    r.data = dataJson;
    resp->setBody(r.toJson());
}

} // namespace webchat

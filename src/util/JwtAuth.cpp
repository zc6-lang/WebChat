#include "util/JwtAuth.h"
#include "util/Utils.h"
#include <jwt-cpp/jwt.h>

namespace webchat {
namespace auth {

JwtManager& JwtManager::instance() {
    static JwtManager inst;
    return inst;
}

void JwtManager::init(const std::string& secret, int expireSec) {
    secret_ = secret;
    expireSec_ = expireSec;
}

std::string JwtManager::sign(int userId, const std::string& username) const {
    auto now = utils::nowSec();
    auto token = jwt::create()
        .set_type("JWT")
        .set_issuer("webchat")
        .set_payload_claim("uid", picojson::value((int64_t)userId))
        .set_payload_claim("uname", picojson::value(username))
        .set_issued_at(std::chrono::system_clock::from_time_t(now))
        .set_expires_at(std::chrono::system_clock::from_time_t(now + expireSec_))
        .sign(jwt::algorithm::hs256{secret_});
    return token;
}

bool JwtManager::verify(const std::string& token, UserClaim* out,
                         std::string* err) const {
    try {
        auto decoded = jwt::decode(token);
        auto verifier = jwt::verify()
            .allow_algorithm(jwt::algorithm::hs256{secret_})
            .with_issuer("webchat");
        verifier.verify(decoded);

        if (out) {
            auto uidClaim = decoded.get_payload_claim("uid");
            auto unameClaim = decoded.get_payload_claim("uname");
            // picojson::value
            const auto& uidVal = uidClaim.to_json();
            const auto& unameVal = unameClaim.to_json();
            out->userId = (int)uidVal.get<int64_t>();
            out->username = unameVal.get<std::string>();
        }
        return true;
    } catch (const std::exception& e) {
        if (err) *err = e.what();
        return false;
    }
}

} // namespace auth
} // namespace webchat

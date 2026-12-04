#pragma once

#include "wsm/paths.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>

namespace wsm::runtime {

inline std::filesystem::path local_api_token_path(const std::string& root = wsm::core::resolve_wsm_root()) {
    return std::filesystem::path(root) / "runtime" / "config" / "api-token-v2";
}

inline std::string read_local_api_token(const std::string& root = wsm::core::resolve_wsm_root()) {
    std::ifstream input(local_api_token_path(root), std::ios::binary);
    std::string token;
    std::getline(input, token);
    if (token.size() != 64) return {};
    for (unsigned char c : token) if (!std::isxdigit(c)) return {};
    return token;
}

inline std::string local_api_auth_header(const std::string& root = wsm::core::resolve_wsm_root()) {
    const std::string token = read_local_api_token(root);
    return token.empty() ? std::string{} : "X-WSM-Token: " + token + "\r\n";
}

} // namespace wsm::runtime

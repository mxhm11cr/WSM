#pragma once

#include <windows.h>
#include <wincrypt.h>

#include <cstring>
#include <string>

namespace wsm::runtime {

inline constexpr char protected_secret_prefix[] = "WSM-DPAPI-1:";

inline bool protect_secret(const std::string& plaintext, std::string& protected_bytes) {
    DATA_BLOB input{static_cast<DWORD>(plaintext.size()),
                    reinterpret_cast<BYTE*>(const_cast<char*>(plaintext.data()))};
    DATA_BLOB output{};
    if (!CryptProtectData(&input, L"WSM runtime credential", nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &output)) return false;
    protected_bytes.assign(protected_secret_prefix);
    protected_bytes.append(reinterpret_cast<const char*>(output.pbData), output.cbData);
    SecureZeroMemory(output.pbData, output.cbData);
    LocalFree(output.pbData);
    return true;
}

inline bool unprotect_secret(const std::string& stored, std::string& plaintext, bool& legacy_plaintext) {
    const size_t prefix_size = sizeof(protected_secret_prefix) - 1;
    legacy_plaintext = stored.compare(0, prefix_size, protected_secret_prefix) != 0;
    if (legacy_plaintext) {
        plaintext = stored;
        return true;
    }
    DATA_BLOB input{static_cast<DWORD>(stored.size() - prefix_size),
                    reinterpret_cast<BYTE*>(const_cast<char*>(stored.data() + prefix_size))};
    DATA_BLOB output{};
    if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output)) return false;
    plaintext.assign(reinterpret_cast<const char*>(output.pbData), output.cbData);
    SecureZeroMemory(output.pbData, output.cbData);
    LocalFree(output.pbData);
    return true;
}

} // namespace wsm::runtime

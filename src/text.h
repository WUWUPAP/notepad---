#pragma once
#include <windows.h>
#include <string>
#include <filesystem>
#include <vector>
namespace fs = std::filesystem;
using std::wstring;
struct Format {
    bool bom = false, crlf = true;
};
inline bool readText(const fs::path &p, wstring &out, Format &fmt) {
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER size{};
    DWORD n = 0;
    bool ok = GetFileSizeEx(h, &size) && size.QuadPart <= 32 * 1024 * 1024;
    std::string bytes(ok ? size.LowPart : 0, '\0');
    if (ok)
        ok = ReadFile(h, bytes.data(), size.LowPart, &n, nullptr) && n == size.LowPart;
    CloseHandle(h);
    if (!ok || bytes.find('\0') != std::string::npos)
        return false;
    fmt.bom = bytes.starts_with("\xef\xbb\xbf");
    fmt.crlf = bytes.find('\n') == std::string::npos || bytes.find("\r\n") != std::string::npos;
    if (fmt.bom)
        bytes.erase(0, 3);
    out.resize(bytes.size());
    if (bytes.empty())
        return true;
    int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()),
                                  out.data(), int(out.size()));
    out.resize(len);
    return len > 0;
}
inline bool writeText(const fs::path &p, wstring text, Format fmt) {
    if (!fmt.crlf) {
        size_t j = 0;
        for (size_t i = 0; i < text.size(); ++i)
            if (text[i] != '\r' || text[i + 1] != '\n')
                text[j++] = text[i];
        text.resize(j);
    }
    int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr,
                                    0, nullptr, nullptr);
    if (!count && !text.empty())
        return false;
    std::string bytes = fmt.bom ? "\xef\xbb\xbf" : "";
    size_t offset = bytes.size();
    bytes.resize(offset + count);
    if (count && !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), int(text.size()),
                                      bytes.data() + offset, count, nullptr, nullptr))
        return false;
    if (bytes.size() > 32 * 1024 * 1024)
        return false;
    auto tmp = p;
    tmp += L".np-" + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    HANDLE h =
        CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    DWORD n = 0;
    bool ok = WriteFile(h, bytes.data(), DWORD(bytes.size()), &n, nullptr) && n == bytes.size() &&
              FlushFileBuffers(h);
    CloseHandle(h);
    if (ok && MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(tmp.c_str());
    return false;
}

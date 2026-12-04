#include "updater.h"
#include "config.h"
#include "il2cpp.h"
#include "i18n.h"
#include "cheats.h"

#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdint>
#include <algorithm>
#include <vector>
#include <string>

static SRWLOCK s_updLock = SRWLOCK_INIT;
static UpdateInfo s_updInfo;
static volatile LONG s_updBusy = 0;

static std::string GetGameDir() {
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    char* slash = strrchr(path, '\\');
    if (slash) *(slash + 1) = '\0';
    return std::string(path);
}

static void SetUpdateState(UpdateState st, const std::string& err = "") {
    AcquireSRWLockExclusive(&s_updLock);
    s_updInfo.state = st;
    if (!err.empty() || st == UpdateState::UpToDate || st == UpdateState::InstalledPendingRestart) {
        s_updInfo.errorDetail = err;
    }
    ReleaseSRWLockExclusive(&s_updLock);
}

UpdateInfo GetUpdateInfoCopy() {
    AcquireSRWLockShared(&s_updLock);
    UpdateInfo copy = s_updInfo;
    ReleaseSRWLockShared(&s_updLock);
    return copy;
}

void CleanupOldUpdateBinary() {
    std::string oldPath = GetGameDir() + "version.dll.old";
    if (GetFileAttributesA(oldPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
        if (DeleteFileA(oldPath.c_str())) {
            Log("Updater: cleaned up previous binary %s", oldPath.c_str());
        }
    }
}

void OpenReleasesPageInBrowser() {
    UpdateInfo info = GetUpdateInfoCopy();
    const std::string& url = (!info.releaseUrl.empty()) ? info.releaseUrl : std::string(MOD_RELEASES_URL);
    ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    LogVerbose("UPDATER", "Opened releases URL in browser: %s", url.c_str());
}

// ── Semver parsing & comparison ────────────────────────────────────────────
struct ParsedVer {
    int major = 0;
    int minor = 0;
    int patch = 0;
    std::string suffix;
    bool valid = false;
};

static ParsedVer ParseVerTag(const std::string& raw) {
    ParsedVer v{};
    if (raw.empty()) return v;
    size_t i = 0;
    while (i < raw.size() && (raw[i] == 'v' || raw[i] == 'V' || raw[i] == ' ')) i++;
    if (i >= raw.size() || !std::isdigit((unsigned char)raw[i])) return v;

    size_t pos = i;
    auto readNum = [&](int& out) -> bool {
        if (pos >= raw.size() || !std::isdigit((unsigned char)raw[pos])) return false;
        long val = 0;
        while (pos < raw.size() && std::isdigit((unsigned char)raw[pos])) {
            val = val * 10 + (raw[pos] - '0');
            if (val > 100000) break;
            pos++;
        }
        out = (int)val;
        return true;
    };

    if (!readNum(v.major)) return v;
    if (pos < raw.size() && raw[pos] == '.') { pos++; readNum(v.minor); }
    if (pos < raw.size() && raw[pos] == '.') { pos++; readNum(v.patch); }
    if (pos < raw.size() && (raw[pos] == '-' || raw[pos] == '+')) {
        v.suffix = raw.substr(pos + 1);
        std::transform(v.suffix.begin(), v.suffix.end(), v.suffix.begin(), ::tolower);
    }
    v.valid = true;
    return v;
}

static bool IsRemoteNewer(const std::string& curStr, const std::string& remStr) {
    ParsedVer cur = ParseVerTag(curStr);
    ParsedVer rem = ParseVerTag(remStr);
    if (!cur.valid || !rem.valid) return false;
    if (rem.major != cur.major) return rem.major > cur.major;
    if (rem.minor != cur.minor) return rem.minor > cur.minor;
    if (rem.patch != cur.patch) return rem.patch > cur.patch;
    // Same numeric triple: stable (empty suffix) beats pre-release
    if (!cur.suffix.empty() && rem.suffix.empty()) return true;
    if (cur.suffix.empty() && !rem.suffix.empty()) return false;
    return rem.suffix > cur.suffix;
}

// ── Minimal JSON helpers for GitHub Releases API ───────────────────────────
static size_t SkipJsonString(const std::string& s, size_t i) {
    // Assumes s[i] == '"'
    i++;
    while (i < s.size()) {
        if (s[i] == '\\') { i += 2; continue; }
        if (s[i] == '"') return i + 1;
        i++;
    }
    return s.size();
}

static size_t FindMatchingBrace(const std::string& s, size_t openPos, char openCh, char closeCh) {
    int depth = 0;
    size_t i = openPos;
    while (i < s.size()) {
        if (s[i] == '"') {
            i = SkipJsonString(s, i);
            continue;
        }
        if (s[i] == openCh) depth++;
        else if (s[i] == closeCh) {
            depth--;
            if (depth == 0) return i;
        }
        i++;
    }
    return std::string::npos;
}

static bool ExtractTopLevelString(const std::string& obj, const char* key, std::string& out) {
    std::string pattern = std::string("\"") + key + "\"";
    size_t i = 0;
    int braceDepth = 0;
    int brackDepth = 0;
    while (i < obj.size()) {
        if (obj[i] == '"') {
            if (braceDepth == 1 && brackDepth == 0 && obj.compare(i, pattern.size(), pattern) == 0) {
                size_t p = i + pattern.size();
                while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t' || obj[p] == '\r' || obj[p] == '\n')) p++;
                if (p < obj.size() && obj[p] == ':') {
                    p++;
                    while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t' || obj[p] == '\r' || obj[p] == '\n')) p++;
                    if (p < obj.size() && obj[p] == '"') {
                        p++;
                        out.clear();
                        while (p < obj.size() && obj[p] != '"') {
                            if (obj[p] == '\\' && p + 1 < obj.size()) {
                                char esc = obj[p + 1];
                                if (esc == '/' || esc == '"' || esc == '\\') out.push_back(esc);
                                p += 2;
                            } else {
                                out.push_back(obj[p++]);
                            }
                        }
                        return true;
                    }
                }
            }
            i = SkipJsonString(obj, i);
            continue;
        }
        if (obj[i] == '{') braceDepth++;
        else if (obj[i] == '}') braceDepth--;
        else if (obj[i] == '[') brackDepth++;
        else if (obj[i] == ']') brackDepth--;
        i++;
    }
    return false;
}

static bool ExtractTopLevelBool(const std::string& obj, const char* key, bool& out) {
    std::string pattern = std::string("\"") + key + "\"";
    size_t i = 0;
    int braceDepth = 0;
    int brackDepth = 0;
    while (i < obj.size()) {
        if (obj[i] == '"') {
            if (braceDepth == 1 && brackDepth == 0 && obj.compare(i, pattern.size(), pattern) == 0) {
                size_t p = i + pattern.size();
                while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t' || obj[p] == '\r' || obj[p] == '\n')) p++;
                if (p < obj.size() && obj[p] == ':') {
                    p++;
                    while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t' || obj[p] == '\r' || obj[p] == '\n')) p++;
                    if (obj.compare(p, 4, "true") == 0) { out = true; return true; }
                    if (obj.compare(p, 5, "false") == 0) { out = false; return true; }
                }
            }
            i = SkipJsonString(obj, i);
            continue;
        }
        if (obj[i] == '{') braceDepth++;
        else if (obj[i] == '}') braceDepth--;
        else if (obj[i] == '[') brackDepth++;
        else if (obj[i] == ']') brackDepth--;
        i++;
    }
    return false;
}

static bool FindTopLevelArrayBounds(const std::string& obj, const char* key, size_t& outStart, size_t& outEnd) {
    std::string pattern = std::string("\"") + key + "\"";
    size_t i = 0;
    int braceDepth = 0;
    int brackDepth = 0;
    while (i < obj.size()) {
        if (obj[i] == '"') {
            if (braceDepth == 1 && brackDepth == 0 && obj.compare(i, pattern.size(), pattern) == 0) {
                size_t p = i + pattern.size();
                while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t' || obj[p] == '\r' || obj[p] == '\n')) p++;
                if (p < obj.size() && obj[p] == ':') {
                    p++;
                    while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t' || obj[p] == '\r' || obj[p] == '\n')) p++;
                    if (p < obj.size() && obj[p] == '[') {
                        size_t endPos = FindMatchingBrace(obj, p, '[', ']');
                        if (endPos != std::string::npos) {
                            outStart = p;
                            outEnd = endPos;
                            return true;
                        }
                    }
                }
            }
            i = SkipJsonString(obj, i);
            continue;
        }
        if (obj[i] == '{') braceDepth++;
        else if (obj[i] == '}') braceDepth--;
        else if (obj[i] == '[') brackDepth++;
        else if (obj[i] == ']') brackDepth--;
        i++;
    }
    return false;
}

static bool ParseGitHubReleasesJson(const std::string& json,
                                    std::string& outTag,
                                    std::string& outHtmlUrl,
                                    std::string& outAssetUrl,
                                    bool& outIsZip) {
    size_t arrStart = json.find('[');
    if (arrStart == std::string::npos) return false;
    size_t pos = arrStart + 1;

    while (pos < json.size()) {
        size_t objStart = json.find('{', pos);
        if (objStart == std::string::npos) break;
        size_t objEnd = FindMatchingBrace(json, objStart, '{', '}');
        if (objEnd == std::string::npos) break;

        std::string relObj = json.substr(objStart, objEnd - objStart + 1);
        pos = objEnd + 1;

        bool isDraft = false;
        ExtractTopLevelBool(relObj, "draft", isDraft);
        if (isDraft) continue;

        if (!ExtractTopLevelString(relObj, "tag_name", outTag) || outTag.empty()) continue;
        ExtractTopLevelString(relObj, "html_url", outHtmlUrl);
        if (outHtmlUrl.empty()) outHtmlUrl = MOD_RELEASES_URL;

        // Parse top-level assets array for version.dll or .zip HTTPS download URL
        outAssetUrl.clear();
        outIsZip = false;
        size_t aStart = 0, aEnd = 0;
        if (FindTopLevelArrayBounds(relObj, "assets", aStart, aEnd)) {
            std::string bestZipUrl;
            std::string bestDllUrl;
            size_t ap = aStart + 1;
            while (ap < aEnd) {
                size_t aoStart = relObj.find('{', ap);
                if (aoStart == std::string::npos || aoStart >= aEnd) break;
                size_t aoEnd = FindMatchingBrace(relObj, aoStart, '{', '}');
                if (aoEnd == std::string::npos || aoEnd > aEnd) break;
                std::string assetObj = relObj.substr(aoStart, aoEnd - aoStart + 1);
                ap = aoEnd + 1;

                std::string aName, aUrl;
                ExtractTopLevelString(assetObj, "name", aName);
                ExtractTopLevelString(assetObj, "browser_download_url", aUrl);
                std::string lowerName = aName;
                std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);
                if (!aUrl.empty() && aUrl.rfind("https://", 0) == 0) {
                    if (lowerName == "version.dll") bestDllUrl = aUrl;
                    else if (lowerName.size() > 4 && lowerName.substr(lowerName.size() - 4) == ".zip" && bestZipUrl.empty()) {
                        bestZipUrl = aUrl;
                    }
                }
            }
            if (!bestDllUrl.empty()) {
                outAssetUrl = bestDllUrl;
                outIsZip = false;
            } else if (!bestZipUrl.empty()) {
                outAssetUrl = bestZipUrl;
                outIsZip = true;
            }
        }
        return true;
    }
    return false;
}

// ── WinHTTP HTTPS GET (string or streaming file) ───────────────────────────
static std::wstring BuildUserAgentWide() {
    std::string ua = std::string("KingdomEnhanced-Mod/") + MOD_VERSION_STR;
    int len = MultiByteToWideChar(CP_UTF8, 0, ua.c_str(), -1, nullptr, 0);
    std::wstring w((len > 1) ? (size_t)(len - 1) : 0, L'\0');
    if (len > 1) MultiByteToWideChar(CP_UTF8, 0, ua.c_str(), -1, &w[0], len);
    return w;
}

static bool HttpGetToMemory(const char* url, std::string& outBody, DWORD& outStatus, std::string& outErr) {
    outBody.clear();
    outStatus = 0;

    int wLen = MultiByteToWideChar(CP_UTF8, 0, url, -1, nullptr, 0);
    if (wLen <= 0) { outErr = "Invalid URL"; return false; }
    std::wstring wUrl(wLen - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, url, -1, &wUrl[0], wLen);

    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {};
    wchar_t path[1024] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath  = path; uc.dwUrlPathLength  = 1024;
    if (!WinHttpCrackUrl(wUrl.c_str(), (DWORD)wUrl.size(), 0, &uc)) {
        outErr = "URL parse failed";
        return false;
    }

    std::wstring ua = BuildUserAgentWide();
    HINTERNET hSession = WinHttpOpen(ua.c_str(),
                                     WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) { outErr = "WinHttpOpen failed"; return false; }

    WinHttpSetTimeouts(hSession, 5000, 6000, 6000, 10000);
    HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        outErr = "Connection failed";
        return false;
    }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path, nullptr,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        outErr = "OpenRequest failed";
        return false;
    }

    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));

    const wchar_t* hdrs = L"Accept: application/vnd.github+json\r\n";
    BOOL sent = WinHttpSendRequest(hRequest, hdrs, (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    if (!sent || !WinHttpReceiveResponse(hRequest, nullptr)) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        outErr = "Network request failed";
        return false;
    }

    DWORD scSize = sizeof(outStatus);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &outStatus, &scSize, WINHTTP_NO_HEADER_INDEX);

    char buf[8192];
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
        if (g_isExiting) break;
        DWORD toRead = std::min<DWORD>(avail, sizeof(buf));
        DWORD readBytes = 0;
        if (WinHttpReadData(hRequest, buf, toRead, &readBytes) && readBytes > 0) {
            outBody.append(buf, readBytes);
            if (outBody.size() > 1024 * 1024) break; // safety cap 1MB for JSON
        } else {
            break;
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return (outStatus >= 200 && outStatus < 300);
}

static bool HttpDownloadToFile(const char* url, const std::string& destPath, std::string& outErr) {
    if (!url || strncmp(url, "https://", 8) != 0) {
        outErr = "Non-HTTPS download URL rejected";
        return false;
    }
    int wLen = MultiByteToWideChar(CP_UTF8, 0, url, -1, nullptr, 0);
    if (wLen <= 0) { outErr = "Invalid asset URL"; return false; }
    std::wstring wUrl(wLen - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, url, -1, &wUrl[0], wLen);

    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {};
    wchar_t path[1024] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 256;
    uc.lpszUrlPath  = path; uc.dwUrlPathLength  = 1024;
    if (!WinHttpCrackUrl(wUrl.c_str(), (DWORD)wUrl.size(), 0, &uc)) {
        outErr = "Invalid download URL";
        return false;
    }

    std::wstring ua = BuildUserAgentWide();
    HINTERNET hSession = WinHttpOpen(ua.c_str(),
                                     WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) { outErr = "WinHttpOpen failed"; return false; }
    WinHttpSetTimeouts(hSession, 5000, 8000, 8000, 30000);

    HINTERNET hConnect = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        outErr = "Download host unreachable";
        return false;
    }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path, nullptr,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        outErr = "Download request failed";
        return false;
    }

    DWORD redir = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redir, sizeof(redir));

    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(hRequest, nullptr)) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        outErr = "Download failed";
        return false;
    }

    DWORD status = 0, scSize = sizeof(status);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &scSize, WINHTTP_NO_HEADER_INDEX);
    if (status < 200 || status >= 300) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        outErr = "HTTP " + std::to_string(status);
        return false;
    }

    DWORD totalLen = 0, clSize = sizeof(totalLen);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &totalLen, &clSize, WINHTTP_NO_HEADER_INDEX);

    FILE* f = fopen(destPath.c_str(), "wb");
    if (!f) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        outErr = "Cannot write temp file";
        return false;
    }

    char buf[16384];
    size_t downloaded = 0;
    bool aborted = false;
    while (true) {
        if (g_isExiting) { aborted = true; outErr = "Exiting"; break; }
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &avail)) {
            aborted = true;
            outErr = "Network stream error";
            break;
        }
        if (avail == 0) break; // clean EOF
        DWORD toRead = std::min<DWORD>(avail, sizeof(buf));
        DWORD readBytes = 0;
        if (!WinHttpReadData(hRequest, buf, toRead, &readBytes)) {
            aborted = true;
            outErr = "Download read error";
            break;
        }
        if (readBytes == 0) break;
        if (fwrite(buf, 1, readBytes, f) != readBytes) {
            aborted = true;
            outErr = "Disk write error";
            break;
        }
        downloaded += readBytes;
        if (downloaded > 64 * 1024 * 1024) {
            aborted = true;
            outErr = "File too large";
            break;
        }
        if (totalLen > 0) {
            int pct = (int)std::min<size_t>(100, (downloaded * 100) / totalLen);
            AcquireSRWLockExclusive(&s_updLock);
            s_updInfo.downloadPercent = pct;
            ReleaseSRWLockExclusive(&s_updLock);
        }
    }

    fclose(f);
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (aborted || downloaded < 1024 || (totalLen > 0 && downloaded != (size_t)totalLen)) {
        DeleteFileA(destPath.c_str());
        if (outErr.empty()) outErr = "Download incomplete";
        return false;
    }
    return true;
}

static std::string EscapePsSingleQuotes(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (char c : s) {
        if (c == '\'') r += "''";
        else r.push_back(c);
    }
    return r;
}

static bool ExtractDllFromZip(const std::string& zipPath, const std::string& outDllPath, std::string& outErr) {
    std::string psCmd =
        "powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \""
        "Add-Type -AssemblyName System.IO.Compression.FileSystem; "
        "$z=[IO.Compression.ZipFile]::OpenRead('" + EscapePsSingleQuotes(zipPath) + "'); "
        "$e=$z.Entries|Where-Object{$_.Name -ieq 'version.dll'}|Select-Object -First 1; "
        "if($e){[IO.Compression.ZipFileExtensions]::ExtractToFile($e,'" + EscapePsSingleQuotes(outDllPath) + "',$true);$z.Dispose();exit 0} "
        "$z.Dispose();exit 2\"";

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::vector<char> cmdBuf(psCmd.begin(), psCmd.end());
    cmdBuf.push_back('\0');

    if (!CreateProcessA(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        outErr = "Failed to launch extractor";
        return false;
    }

    DWORD waitRes = WaitForSingleObject(pi.hProcess, 25000);
    DWORD exitCode = 1;
    if (waitRes == WAIT_OBJECT_0) {
        GetExitCodeProcess(pi.hProcess, &exitCode);
    } else {
        TerminateProcess(pi.hProcess, 1);
    }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    if (waitRes != WAIT_OBJECT_0 || exitCode != 0) {
        outErr = "version.dll not found in release zip";
        return false;
    }
    return true;
}

static bool ValidatePE64Dll(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz < 65536) { fclose(f); return false; }
    fseek(f, 0, SEEK_SET);
    unsigned char hdr[0x100] = {};
    if (fread(hdr, 1, sizeof(hdr), f) < 0x40 || hdr[0] != 'M' || hdr[1] != 'Z') {
        fclose(f);
        return false;
    }
    uint32_t lfanew = *(uint32_t*)(hdr + 0x3C);
    if (lfanew < 0x40 || lfanew > (uint32_t)(sz - 26)) {
        fclose(f);
        return false;
    }
    fseek(f, (long)lfanew, SEEK_SET);
    unsigned char pe[26] = {};
    if (fread(pe, 1, 26, f) < 26) {
        fclose(f);
        return false;
    }
    fclose(f);
    if (pe[0] != 'P' || pe[1] != 'E' || pe[2] != 0 || pe[3] != 0) return false;
    uint16_t machine = *(uint16_t*)(pe + 4);
    uint16_t characteristics = *(uint16_t*)(pe + 22);
    uint16_t optMagic = *(uint16_t*)(pe + 24);
    return (machine == 0x8664) && ((characteristics & 0x2000) != 0) && (optMagic == 0x020B);
}

static void RunInstallSequence() {
    UpdateInfo info = GetUpdateInfoCopy();
    if (info.downloadUrl.empty()) {
        SetUpdateState(UpdateState::Error, "No downloadable release asset found");
        return;
    }

    AcquireSRWLockExclusive(&s_updLock);
    s_updInfo.state = UpdateState::Downloading;
    s_updInfo.downloadPercent = 0;
    s_updInfo.errorDetail.clear();
    ReleaseSRWLockExclusive(&s_updLock);

    std::string dir = GetGameDir();
    std::string tempZip = dir + "KingdomEnhanced_update.zip";
    std::string newDll  = dir + "version.dll.new";
    std::string curDll  = dir + "version.dll";
    std::string oldDll  = dir + "version.dll.old";

    std::string err;
    std::string dlTarget = info.assetIsZip ? tempZip : newDll;
    LogVerbose("UPDATER", "Downloading update %s from %s", info.latestTag.c_str(), info.downloadUrl.c_str());
    if (!HttpDownloadToFile(info.downloadUrl.c_str(), dlTarget, err)) {
        SetUpdateState(UpdateState::Error, err);
        Log("Updater: download failed: %s", err.c_str());
        return;
    }

    SetUpdateState(UpdateState::Installing);
    if (info.assetIsZip) {
        if (!ExtractDllFromZip(tempZip, newDll, err)) {
            DeleteFileA(tempZip.c_str());
            SetUpdateState(UpdateState::Error, err);
            Log("Updater: zip extract failed: %s", err.c_str());
            return;
        }
        DeleteFileA(tempZip.c_str());
    }

    if (!ValidatePE64Dll(newDll)) {
        DeleteFileA(newDll.c_str());
        SetUpdateState(UpdateState::Error, "Downloaded file is not a valid 64-bit DLL");
        Log("Updater: PE64 validation failed");
        return;
    }

    // Rename running DLL -> version.dll.old (supported on Windows for loaded DLLs)
    DeleteFileA(oldDll.c_str());
    if (!MoveFileExA(curDll.c_str(), oldDll.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(newDll.c_str());
        SetUpdateState(UpdateState::Error, "Could not rename active version.dll");
        Log("Updater: MoveFileExA cur->old failed (err=%lu)", GetLastError());
        return;
    }
    if (!MoveFileExA(newDll.c_str(), curDll.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        // Rollback cleanly so the user is never left without version.dll
        MoveFileExA(oldDll.c_str(), curDll.c_str(), MOVEFILE_REPLACE_EXISTING);
        DeleteFileA(newDll.c_str());
        SetUpdateState(UpdateState::Error, "Could not place updated version.dll");
        Log("Updater: MoveFileExA new->cur failed (err=%lu)", GetLastError());
        return;
    }

    SetUpdateState(UpdateState::InstalledPendingRestart);
    Log("Updater: staged %s successfully (restart game to apply)", info.latestTag.c_str());
    AddToast(TR_RAW("TOAST_UPDATER_TAG"), LogType::Success,
             TR_RAW("TOAST_UPDATE_INSTALLED_FMT"), info.latestTag.c_str());
}

struct CheckThreadParams {
    bool isStartup;
};

static DWORD WINAPI CheckThreadProc(LPVOID param) {
    CheckThreadParams* p = (CheckThreadParams*)param;
    bool isStartup = p ? p->isStartup : false;
    delete p;

    if (isStartup) {
        for (int i = 0; i < 30 && !g_isExiting; i++) Sleep(100);
        if (g_isExiting) return 0;
        if (GetUpdateInfoCopy().state != UpdateState::Idle) return 0;
        if (InterlockedCompareExchange(&s_updBusy, 1, 0) != 0) return 0;
    }

    SetUpdateState(UpdateState::Checking);
    LogVerbose("UPDATER", "Checking GitHub releases for %s (startup=%d)", MOD_VERSION_STR, isStartup ? 1 : 0);

    std::string body, err;
    DWORD status = 0;
    const char* apiUrl = "https://api.github.com/repos/Zaykus/KingdomEnhanced/releases?per_page=5";
    if (!HttpGetToMemory(apiUrl, body, status, err)) {
        std::string msg = err.empty() ? ("HTTP " + std::to_string(status)) : err;
        SetUpdateState(UpdateState::Error, msg);
        LogVerbose("UPDATER", "GitHub check failed: %s", msg.c_str());
        InterlockedExchange(&s_updBusy, 0);
        return 0;
    }

    std::string latestTag, htmlUrl, assetUrl;
    bool isZip = false;
    if (!ParseGitHubReleasesJson(body, latestTag, htmlUrl, assetUrl, isZip)) {
        SetUpdateState(UpdateState::Error, "No releases published on GitHub yet");
        LogVerbose("UPDATER", "No published non-draft releases found");
        InterlockedExchange(&s_updBusy, 0);
        return 0;
    }

    bool newer = IsRemoteNewer(MOD_VERSION_STR, latestTag);
    AcquireSRWLockExclusive(&s_updLock);
    s_updInfo.latestTag = latestTag;
    s_updInfo.releaseUrl = htmlUrl;
    s_updInfo.downloadUrl = assetUrl;
    s_updInfo.assetIsZip = isZip;
    s_updInfo.errorDetail.clear();
    s_updInfo.state = newer ? UpdateState::UpdateAvailable : UpdateState::UpToDate;
    ReleaseSRWLockExclusive(&s_updLock);

    if (newer) {
        Log("Updater: new release available %s (current %s)", latestTag.c_str(), MOD_VERSION_STR);
        LogVerbose("UPDATER", "Update available: %s -> %s (asset=%s)",
                   MOD_VERSION_STR, latestTag.c_str(), assetUrl.empty() ? "none" : assetUrl.c_str());
        AddToast(TR_RAW("TOAST_UPDATER_TAG"), LogType::Action,
                 TR_RAW("TOAST_UPDATE_AVAIL_FMT"), latestTag.c_str());

        if (isStartup && g_config.autoInstallUpdates && !assetUrl.empty() && !g_isExiting) {
            RunInstallSequence();
        }
    } else {
        LogVerbose("UPDATER", "Up to date (%s, latest remote=%s)", MOD_VERSION_STR, latestTag.c_str());
        if (!isStartup) {
            AddToast(TR_RAW("TOAST_UPDATER_TAG"), LogType::Info, "%s", TR_RAW("TOAST_UPDATE_UPTODATE"));
        }
    }

    InterlockedExchange(&s_updBusy, 0);
    return 0;
}

static DWORD WINAPI InstallThreadProc(LPVOID) {
    RunInstallSequence();
    InterlockedExchange(&s_updBusy, 0);
    return 0;
}

void CheckForUpdatesAsync(bool isStartup) {
    if (g_isExiting) return;
    if (GetUpdateInfoCopy().state == UpdateState::InstalledPendingRestart) return;
    if (!isStartup && InterlockedCompareExchange(&s_updBusy, 1, 0) != 0) return;
    CheckThreadParams* p = new CheckThreadParams{ isStartup };
    HANDLE h = CreateThread(nullptr, 0, CheckThreadProc, p, 0, nullptr);
    if (h) CloseHandle(h);
    else {
        delete p;
        if (!isStartup) InterlockedExchange(&s_updBusy, 0);
    }
}

void DownloadAndInstallUpdateAsync() {
    if (g_isExiting) return;
    if (InterlockedCompareExchange(&s_updBusy, 1, 0) != 0) return;
    HANDLE h = CreateThread(nullptr, 0, InstallThreadProc, nullptr, 0, nullptr);
    if (h) CloseHandle(h);
    else InterlockedExchange(&s_updBusy, 0);
}

void InitUpdater() {
    if (g_config.checkUpdatesOnStartup) {
        CheckForUpdatesAsync(true);
    }
}

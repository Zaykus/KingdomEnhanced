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

static void SetUpdateState(UpdateState st, const std::string& err = "") {
    AcquireSRWLockExclusive(&s_updLock);
    s_updInfo.state = st;
    if (!err.empty() || st == UpdateState::UpToDate) {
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

static bool ParseGitHubReleasesJson(const std::string& json,
                                    std::string& outTag,
                                    std::string& outHtmlUrl) {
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
        return true;
    }
    return false;
}

// ── WinHTTP Read-Only HTTPS GET ────────────────────────────────────────────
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

    std::string latestTag, htmlUrl;
    if (!ParseGitHubReleasesJson(body, latestTag, htmlUrl)) {
        SetUpdateState(UpdateState::Error, "No releases published on GitHub yet");
        LogVerbose("UPDATER", "No published non-draft releases found");
        InterlockedExchange(&s_updBusy, 0);
        return 0;
    }

    bool newer = IsRemoteNewer(MOD_VERSION_STR, latestTag);
    AcquireSRWLockExclusive(&s_updLock);
    s_updInfo.latestTag = latestTag;
    s_updInfo.releaseUrl = htmlUrl;
    s_updInfo.errorDetail.clear();
    s_updInfo.state = newer ? UpdateState::UpdateAvailable : UpdateState::UpToDate;
    ReleaseSRWLockExclusive(&s_updLock);

    if (newer) {
        Log("Updater: new release available %s (current %s)", latestTag.c_str(), MOD_VERSION_STR);
        LogVerbose("UPDATER", "Update available: %s -> %s", MOD_VERSION_STR, latestTag.c_str());
        AddToast(TR_RAW("TOAST_UPDATER_TAG"), LogType::Action,
                 TR_RAW("TOAST_UPDATE_AVAIL_FMT"), latestTag.c_str());
    } else {
        LogVerbose("UPDATER", "Up to date (%s, latest remote=%s)", MOD_VERSION_STR, latestTag.c_str());
        if (!isStartup) {
            AddToast(TR_RAW("TOAST_UPDATER_TAG"), LogType::Info, "%s", TR_RAW("TOAST_UPDATE_UPTODATE"));
        }
    }

    InterlockedExchange(&s_updBusy, 0);
    return 0;
}

void CheckForUpdatesAsync(bool isStartup) {
    if (g_isExiting) return;
    if (!isStartup && InterlockedCompareExchange(&s_updBusy, 1, 0) != 0) return;
    CheckThreadParams* p = new CheckThreadParams{ isStartup };
    HANDLE h = CreateThread(nullptr, 0, CheckThreadProc, p, 0, nullptr);
    if (h) CloseHandle(h);
    else {
        delete p;
        if (!isStartup) InterlockedExchange(&s_updBusy, 0);
    }
}

void InitUpdater() {
    if (g_config.checkUpdatesOnStartup) {
        CheckForUpdatesAsync(true);
    }
}

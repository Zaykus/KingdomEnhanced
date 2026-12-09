#include "il2cpp.h"
#include "config.h"
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <atomic>
#include "MinHook.h"

t_domain_get               il2cpp_domain_get = nullptr;
t_thread_attach            il2cpp_thread_attach = nullptr;
t_thread_detach            il2cpp_thread_detach = nullptr;
t_domain_assembly_open     il2cpp_domain_assembly_open = nullptr;
t_assembly_get_image       il2cpp_assembly_get_image = nullptr;
t_class_from_name          il2cpp_class_from_name = nullptr;
t_class_get_methods        il2cpp_class_get_methods = nullptr;
t_method_get_name          il2cpp_method_get_name = nullptr;
t_method_get_param_count   il2cpp_method_get_param_count = nullptr;
t_method_is_generic        il2cpp_method_is_generic = nullptr;
t_method_get_param         il2cpp_method_get_param = nullptr;
t_method_get_param_name    il2cpp_method_get_param_name = nullptr;
t_type_get_name            il2cpp_type_get_name = nullptr;
t_class_get_field_from_name il2cpp_class_get_field_from_name = nullptr;
t_class_get_parent         il2cpp_class_get_parent = nullptr;
t_field_get_offset         il2cpp_field_get_offset = nullptr;
t_field_static_get_value   il2cpp_field_static_get_value = nullptr;
t_field_static_set_value   il2cpp_field_static_set_value = nullptr;
t_string_new               il2cpp_string_new = nullptr;
t_array_length             il2cpp_array_length = nullptr;
t_class_get_type           il2cpp_class_get_type = nullptr;
t_type_get_object          il2cpp_type_get_object = nullptr;
t_runtime_invoke           il2cpp_runtime_invoke = nullptr;
t_object_unbox             il2cpp_object_unbox = nullptr;
t_object_new               il2cpp_object_new = nullptr;

static t_GetComponentObj raw_get_gameObject = nullptr;
static t_GetComponentObj raw_get_transform = nullptr;

// Validates Component->m_GameObject (native offset +0x20) before calling UnityPlayer's
// Component::GetGameObject / GetTransform, which dereferences [m_GameObject + 0x18]
// without checking for tagged tombstone values such as 0x200000001.
static bool IsComponentGameObjectValid(void* comp) {
    if (!IsUnityObjectAlive(comp)) return false;
    void* nativePtr = *(void**)((char*)comp + 0x10);
    void* mGameObject = *(void**)((char*)nativePtr + 0x20);
    if (mGameObject) {
        if (!IsValidUserPointer(mGameObject)) return false;
        void* inner = *(void**)((char*)mGameObject + 0x18);
        if (inner && (((uintptr_t)inner & 0x1) == 0) && !IsValidUserPointer(inner)) return false;
    }
    return true;
}

static void* SafeGetGameObjectImpl(void* comp, const void* mi) {
    if (!raw_get_gameObject || !IsComponentGameObjectValid(comp)) return nullptr;
    void* go = raw_get_gameObject(comp, mi);
    return (go && IsUnityObjectAlive(go)) ? go : nullptr;
}

static void* SafeGetTransformImpl(void* comp, const void* mi) {
    if (!raw_get_transform || !IsComponentGameObjectValid(comp)) return nullptr;
    void* tr = raw_get_transform(comp, mi);
    return (tr && IsUnityObjectAlive(tr)) ? tr : nullptr;
}

t_GetComponentObj fn_get_gameObject = nullptr;
t_GetComponentObj fn_get_transform = nullptr;
t_GetComponentObj fn_go_get_transform = nullptr;
t_GetPosition     fn_get_position = nullptr;
t_SetPosition     fn_set_position = nullptr;
t_FindObjectsOfTypeAll fn_FindAll = nullptr;
t_GetComponentT  fn_GetComponent = nullptr;
t_GetActiveInHierarchy fn_ActiveInHier = nullptr;
t_SpawnGO fn_SpawnGO = nullptr;
t_set_lockState fn_set_lockState = nullptr;
t_set_visible   fn_set_visible   = nullptr;
t_Camera_get_main fn_Camera_get_main = nullptr;
t_Camera_WorldToScreenPoint fn_Camera_WorldToScreenPoint = nullptr;
t_IsNativeObjectAlive fn_IsNativeObjectAlive = nullptr;
t_op_Implicit         fn_op_Implicit = nullptr;

void *mi_get_gameObject = nullptr, *mi_get_transform = nullptr, *mi_go_get_transform = nullptr, *mi_get_position = nullptr;
void *mi_set_position = nullptr, *mi_FindAll = nullptr, *mi_GetComponent = nullptr, *mi_ActiveInHier = nullptr, *mi_SpawnGO = nullptr;
void *mi_set_lockState = nullptr, *mi_set_visible = nullptr;
void *mi_Camera_get_main = nullptr, *mi_Camera_WorldToScreenPoint = nullptr;
void *mi_IsNativeObjectAlive = nullptr, *mi_op_Implicit = nullptr;


static char g_logPath[MAX_PATH] = "";
static SRWLOCK g_logLock = SRWLOCK_INIT;
static std::vector<LogMessage> g_logHistory;
static const size_t MAX_LOG_HISTORY = 1500;

static void InitLogPath() {
    if (g_logPath[0] != '\0') return;
    AcquireSRWLockExclusive(&g_logLock);
    if (g_logPath[0] == '\0') {
        char path[MAX_PATH];
        GetModuleFileNameA(nullptr, path, MAX_PATH);
        char* slash = strrchr(path, '\\');
        if (slash) *(slash + 1) = '\0';
        snprintf(g_logPath, MAX_PATH, "%sKingdomEnhanced.log", path);
    }
    ReleaseSRWLockExclusive(&g_logLock);
}

static FILE* s_logFile = nullptr;
static DWORD s_lastLogFlushTick = 0;

static void WriteLogLineBuffered(const char* line, bool forceFlush = false) {
    if (!s_logFile) {
        s_logFile = fopen(g_logPath, "a");
        if (s_logFile) {
            static char s_logBuf[16384];
            setvbuf(s_logFile, s_logBuf, _IOFBF, sizeof(s_logBuf));
        }
    }
    if (s_logFile) {
        fputs(line, s_logFile);
        DWORD now = GetTickCount();
        if (forceFlush || (now - s_lastLogFlushTick >= 3000)) {
            fflush(s_logFile);
            s_lastLogFlushTick = now;
        }
    }
}

void Log(const char* fmt, ...) {
    InitLogPath();
    AcquireSRWLockExclusive(&g_logLock);
    SYSTEMTIME t; GetLocalTime(&t);
    char timeBuf[16];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond);

    char msgBuf[256];
    va_list ap; va_start(ap, fmt); vsnprintf(msgBuf, sizeof(msgBuf), fmt, ap); va_end(ap);

    char outLine[320];
    snprintf(outLine, sizeof(outLine), "[%s] %s\n", timeBuf, msgBuf);
    WriteLogLineBuffered(outLine, false);

    LogMessage lm{};
    strcpy_s(lm.time, timeBuf);
    lm.type = LogType::Info;
    strcpy_s(lm.text, msgBuf);
    if (g_logHistory.size() >= MAX_LOG_HISTORY) {
        g_logHistory.erase(g_logHistory.begin(), g_logHistory.begin() + 50);
    }
    g_logHistory.push_back(lm);

    ReleaseSRWLockExclusive(&g_logLock);
}

#include "arabic_shaper.h"
#include "i18n.h"

// ---------------- Bottom-Right Toast Notifications ----------------
static std::vector<ToastNotification> g_activeToasts;
static const size_t MAX_ACTIVE_TOASTS = 6;

static std::string FormatForImGuiDisplay(const char* raw) {
    if (!raw) return "";
    std::string s(raw);
    if (GetLanguage() == Lang::Arabic && HasArabic(s)) {
        return ShapeDynamic(s);
    }
    return s;
}

static SRWLOCK g_toastLock = SRWLOCK_INIT;
static std::atomic<int> g_activeToastCount{0};

static void AddToastLocked(const char* action, LogType type, const char* text) {
    if (!action || !text) return;
    ToastNotification toast{};
    std::string shapedAction = FormatForImGuiDisplay(action);
    std::string shapedText = FormatForImGuiDisplay(text);
    strncpy_s(toast.action, sizeof(toast.action), shapedAction.c_str(), _TRUNCATE);
    strncpy_s(toast.text, sizeof(toast.text), shapedText.c_str(), _TRUNCATE);
    toast.type = type;
    toast.timestampMs = GetTickCount64();
    toast.durationSec = 3.5f;

    if (g_activeToasts.size() >= MAX_ACTIVE_TOASTS) {
        g_activeToasts.erase(g_activeToasts.begin());
    }
    g_activeToasts.push_back(toast);
    g_activeToastCount.store((int)g_activeToasts.size(), std::memory_order_release);
}

void AddToast(const char* action, LogType type, const char* fmt, ...) {
    if (!g_config.showNotifications) return;
    char detailBuf[512];
    va_list ap; va_start(ap, fmt); vsnprintf(detailBuf, sizeof(detailBuf), fmt, ap); va_end(ap);
    detailBuf[sizeof(detailBuf) - 1] = '\0';
    AcquireSRWLockExclusive(&g_toastLock);
    AddToastLocked(action, type, detailBuf);
    ReleaseSRWLockExclusive(&g_toastLock);
}

bool HasActiveToasts() {
    return g_activeToastCount.load(std::memory_order_acquire) > 0;
}

std::vector<ToastNotification> GetActiveToasts() {
    if (g_activeToastCount.load(std::memory_order_acquire) == 0) {
        return {};
    }
    AcquireSRWLockExclusive(&g_toastLock);
    ULONGLONG now = GetTickCount64();
    for (auto it = g_activeToasts.begin(); it != g_activeToasts.end();) {
        float age = (float)(now - it->timestampMs) / 1000.0f;
        if (age >= it->durationSec) {
            it = g_activeToasts.erase(it);
        } else {
            ++it;
        }
    }
    g_activeToastCount.store((int)g_activeToasts.size(), std::memory_order_release);
    std::vector<ToastNotification> copy = g_activeToasts;
    ReleaseSRWLockExclusive(&g_toastLock);
    return copy;
}

void LogVerbose(const char* category, const char* fmt, ...) {
    if (!g_config.verboseLogs) return;
    InitLogPath();
    AcquireSRWLockExclusive(&g_logLock);
    SYSTEMTIME t; GetLocalTime(&t);
    char timeBuf[16];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond);

    char detailBuf[448];
    va_list ap; va_start(ap, fmt); vsnprintf(detailBuf, sizeof(detailBuf), fmt, ap); va_end(ap);
    detailBuf[sizeof(detailBuf) - 1] = '\0';

    const char* cat = category ? category : "DETAIL";
    char outLine[576];
    snprintf(outLine, sizeof(outLine), "[%s] [DETAIL] [%s] %s\n", timeBuf, cat, detailBuf);
    WriteLogLineBuffered(outLine, false);

    LogMessage lm{};
    strcpy_s(lm.time, timeBuf);
    lm.type = LogType::Verbose;
    std::string displayDetail = FormatForImGuiDisplay(detailBuf);
    snprintf(lm.text, sizeof(lm.text), "[%s] %s", cat, displayDetail.c_str());
    if (g_logHistory.size() >= MAX_LOG_HISTORY) {
        g_logHistory.erase(g_logHistory.begin(), g_logHistory.begin() + 100);
    }
    g_logHistory.push_back(lm);

    ReleaseSRWLockExclusive(&g_logLock);
}

void LogAction(const char* action, LogType type, const char* fmt, ...) {
    InitLogPath();
    AcquireSRWLockExclusive(&g_logLock);
    SYSTEMTIME t; GetLocalTime(&t);
    char timeBuf[16];
    snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d", t.wHour, t.wMinute, t.wSecond);

    char detailBuf[512];
    va_list ap; va_start(ap, fmt); vsnprintf(detailBuf, sizeof(detailBuf), fmt, ap); va_end(ap);
    detailBuf[sizeof(detailBuf) - 1] = '\0';

    const char* statusTag = "[INFO]";
    if (type == LogType::Success) statusTag = "[SUCCESS]";
    else if (type == LogType::Error) statusTag = "[FAILED]";
    else if (type == LogType::Action) statusTag = "[ACTION]";

    char lineBuf[640];
    snprintf(lineBuf, sizeof(lineBuf), "[%s] %s: %s", action, statusTag, detailBuf);

    char outLine[576];
    snprintf(outLine, sizeof(outLine), "[%s] %s\n", timeBuf, lineBuf);
    WriteLogLineBuffered(outLine, type == LogType::Error);

    LogMessage lm{};
    strcpy_s(lm.time, timeBuf);
    lm.type = type;
    std::string displayDetail = FormatForImGuiDisplay(detailBuf);
    snprintf(lm.text, sizeof(lm.text), "[%s] %s", action, displayDetail.c_str());
    if (g_logHistory.size() >= MAX_LOG_HISTORY) {
        g_logHistory.erase(g_logHistory.begin(), g_logHistory.begin() + 50);
    }
    g_logHistory.push_back(lm);

    ReleaseSRWLockExclusive(&g_logLock);

    if (g_config.showNotifications) {
        AcquireSRWLockExclusive(&g_toastLock);
        AddToastLocked(action, type, detailBuf);
        ReleaseSRWLockExclusive(&g_toastLock);
    }
}

void LogAction(const char* action, bool success, const char* fmt, ...) {
    char detailBuf[512];
    va_list ap; va_start(ap, fmt); vsnprintf(detailBuf, sizeof(detailBuf), fmt, ap); va_end(ap);
    detailBuf[sizeof(detailBuf) - 1] = '\0';
    LogAction(action, success ? LogType::Success : LogType::Error, "%s", detailBuf);
}

std::vector<LogMessage> GetLogBufferCopy() {
    InitLogPath();
    AcquireSRWLockExclusive(&g_logLock);
    std::vector<LogMessage> copy = g_logHistory;
    ReleaseSRWLockExclusive(&g_logLock);
    return copy;
}

void ClearLogBuffer() {
    InitLogPath();
    AcquireSRWLockExclusive(&g_logLock);
    g_logHistory.clear();
    if (s_logFile) {
        fclose(s_logFile);
        s_logFile = nullptr;
    }
    FILE* f = fopen(g_logPath, "w");
    if (f) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f, "[%02d:%02d:%02d] --- Log Cleared by User ---\n", t.wHour, t.wMinute, t.wSecond);
        fclose(f);
    }
    ReleaseSRWLockExclusive(&g_logLock);
}

const char* GetLogFilePath() {
    InitLogPath();
    return g_logPath;
}


bool InitIL2CPP(HMODULE ga) {
    if (!ga) return false;

    #define BIND(name) name = (decltype(name))GetProcAddress(ga, #name); if(!name) Log("Missing il2cpp export: %s", #name);
    BIND(il2cpp_domain_get);
    BIND(il2cpp_thread_attach);
    BIND(il2cpp_thread_detach);
    BIND(il2cpp_domain_assembly_open);
    BIND(il2cpp_assembly_get_image);
    BIND(il2cpp_class_from_name);
    BIND(il2cpp_class_get_methods);
    BIND(il2cpp_method_get_name);
    BIND(il2cpp_method_get_param_count);
    BIND(il2cpp_method_is_generic);
    BIND(il2cpp_method_get_param);
    BIND(il2cpp_method_get_param_name);
    BIND(il2cpp_type_get_name);
    BIND(il2cpp_class_get_field_from_name);
    BIND(il2cpp_class_get_parent);
    BIND(il2cpp_field_get_offset);
    BIND(il2cpp_field_static_get_value);
    BIND(il2cpp_field_static_set_value);
    BIND(il2cpp_string_new);
    BIND(il2cpp_array_length);
    BIND(il2cpp_class_get_type);
    BIND(il2cpp_type_get_object);
    BIND(il2cpp_runtime_invoke);
    BIND(il2cpp_object_unbox);
    BIND(il2cpp_object_new);
    #undef BIND

    EnsureAttached();


    void* domain = il2cpp_domain_get ? il2cpp_domain_get() : nullptr;
    if (domain && il2cpp_thread_attach) {
        il2cpp_thread_attach(domain);
    }

    // Resolve fundamental UnityEngine.Component / GameObject / Transform methods
    void* cComponent = FindClass("UnityEngine.CoreModule", "UnityEngine", "Component");
    if (cComponent) {
        mi_get_gameObject = FindMethod(cComponent, "get_gameObject", 0);
        mi_get_transform  = FindMethod(cComponent, "get_transform", 0);
        raw_get_gameObject = (t_GetComponentObj)MethodPtr(mi_get_gameObject);
        raw_get_transform  = (t_GetComponentObj)MethodPtr(mi_get_transform);
        fn_get_gameObject = raw_get_gameObject ? SafeGetGameObjectImpl : nullptr;
        fn_get_transform  = raw_get_transform  ? SafeGetTransformImpl  : nullptr;
    }

    void* cGameObject = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
    if (cGameObject) {
        mi_go_get_transform = FindMethod(cGameObject, "get_transform", 0);
        fn_go_get_transform = (t_GetComponentObj)MethodPtr(mi_go_get_transform);
    }

    void* cTransform = FindClass("UnityEngine.CoreModule", "UnityEngine", "Transform");
    if (cTransform) {
        mi_get_position = FindMethod(cTransform, "get_position", 0);
        mi_set_position = FindMethod(cTransform, "set_position", 1);
        fn_get_position = (t_GetPosition)MethodPtr(mi_get_position);
        fn_set_position = (t_SetPosition)MethodPtr(mi_set_position);
    }

    void* cResources = FindClass("UnityEngine.CoreModule", "UnityEngine", "Resources");
    if (cResources) {
        mi_FindAll = FindMethod(cResources, "FindObjectsOfTypeAll", 1);
        fn_FindAll = (t_FindObjectsOfTypeAll)MethodPtr(mi_FindAll);
    }

    // Prefer UnityEngine.Object.FindObjectsOfType(Type) over Resources.FindObjectsOfTypeAll(Type)
    // so scene scans only iterate active scene objects and never scan unloaded/prefab assets in memory!
    void* cObject = FindClass("UnityEngine.CoreModule", "UnityEngine", "Object");
    if (cObject) {
        mi_IsNativeObjectAlive = FindMethod(cObject, "IsNativeObjectAlive", 1);
        if (mi_IsNativeObjectAlive) {
            fn_IsNativeObjectAlive = (t_IsNativeObjectAlive)MethodPtr(mi_IsNativeObjectAlive);
        }
        mi_op_Implicit = FindMethod(cObject, "op_Implicit", 1);
        if (mi_op_Implicit) {
            fn_op_Implicit = (t_op_Implicit)MethodPtr(mi_op_Implicit);
        }
        Log("InitIL2CPP: UnityEngine.Object methods (IsNativeObjectAlive=%p, op_Implicit=%p)",
            fn_IsNativeObjectAlive, fn_op_Implicit);

        void* miSceneFind = FindMethod(cObject, "FindObjectsOfType", 1);
        if (miSceneFind && MethodPtr(miSceneFind)) {
            mi_FindAll = miSceneFind;
            fn_FindAll = (t_FindObjectsOfTypeAll)MethodPtr(miSceneFind);
            Log("InitIL2CPP: Using fast Object.FindObjectsOfType (%p) for scene scans", fn_FindAll);
        }
    }

    void* cGO = FindClass("UnityEngine.CoreModule", "UnityEngine", "GameObject");
    if (cGO) {
        mi_GetComponent = FindMethod(cGO, "GetComponent", 1);
        mi_ActiveInHier = FindMethod(cGO, "get_activeInHierarchy", 0);
        fn_GetComponent = (t_GetComponentT)MethodPtr(mi_GetComponent);
        fn_ActiveInHier = (t_GetActiveInHierarchy)MethodPtr(mi_ActiveInHier);
    }

    void* cCursor = FindClass("UnityEngine.CoreModule", "UnityEngine", "Cursor");
    if (cCursor) {
        mi_set_lockState = FindMethod(cCursor, "set_lockState", 1);
        mi_set_visible   = FindMethod(cCursor, "set_visible", 1);
        fn_set_lockState = (t_set_lockState)MethodPtr(mi_set_lockState);
        fn_set_visible   = (t_set_visible)MethodPtr(mi_set_visible);
        Log("InitIL2CPP: UnityEngine.Cursor found (lockState=%p, visible=%p)", fn_set_lockState, fn_set_visible);
    }

    void* cCamera = FindClass("UnityEngine.CoreModule", "UnityEngine", "Camera");
    if (cCamera) {
        mi_Camera_get_main = FindMethod(cCamera, "get_main", 0);
        mi_Camera_WorldToScreenPoint = FindMethod(cCamera, "WorldToScreenPoint", 1);
        if (mi_Camera_get_main) fn_Camera_get_main = (t_Camera_get_main)MethodPtr(mi_Camera_get_main);
        if (mi_Camera_WorldToScreenPoint) fn_Camera_WorldToScreenPoint = (t_Camera_WorldToScreenPoint)MethodPtr(mi_Camera_WorldToScreenPoint);
        Log("InitIL2CPP: UnityEngine.Camera found (get_main=%p, WorldToScreenPoint=%p)", fn_Camera_get_main, fn_Camera_WorldToScreenPoint);
    }

    Log("InitIL2CPP: core reflection initialized successfully");
    return true;
}



void* FindClass(const char* assemblyName, const char* namespaze, const char* className) {
    EnsureAttached();
    if (!il2cpp_domain_get || !il2cpp_domain_assembly_open || !il2cpp_assembly_get_image || !il2cpp_class_from_name)
        return nullptr;


    void* domain = il2cpp_domain_get();
    if (!domain) return nullptr;

    void* assembly = il2cpp_domain_assembly_open(domain, assemblyName);
    if (!assembly) return nullptr;

    void* image = il2cpp_assembly_get_image(assembly);
    if (!image) return nullptr;

    return il2cpp_class_from_name(image, namespaze, className);
}

void* FindMethod(void* klass, const char* name, int argc, bool allowGeneric) {
    if (!klass || !il2cpp_class_get_methods) return nullptr;
    void* cur = klass;
    while (cur) {
        void* iter = nullptr;
        void* m = nullptr;
        while ((m = il2cpp_class_get_methods(cur, &iter)) != nullptr) {
            if (strcmp(il2cpp_method_get_name(m), name) != 0) continue;
            if ((int)il2cpp_method_get_param_count(m) != argc) continue;
            if (!allowGeneric && il2cpp_method_is_generic(m)) continue;
            return m;
        }
        if (!il2cpp_class_get_parent) break;
        cur = il2cpp_class_get_parent(cur);
    }
    return nullptr;
}

void* FindMethodByParam(void* klass, const char* name, int argc, const char* firstParamSubstr) {
    if (!klass || !il2cpp_class_get_methods) return nullptr;
    void* cur = klass;
    while (cur) {
        void* iter = nullptr;
        void* m = nullptr;
        while ((m = il2cpp_class_get_methods(cur, &iter)) != nullptr) {
            if (strcmp(il2cpp_method_get_name(m), name) != 0) continue;
            if ((int)il2cpp_method_get_param_count(m) != argc) continue;
            if (il2cpp_method_is_generic(m)) continue;
            if (!firstParamSubstr) return m;

            // 1. Check parameter name (e.g. "newTag")
            if (il2cpp_method_get_param_name) {
                const char* pname = il2cpp_method_get_param_name(m, 0);
                if (pname && strstr(pname, firstParamSubstr)) return m;
            }
            // 2. Check parameter type name (e.g. "String" or "System.String")
            if (il2cpp_method_get_param && il2cpp_type_get_name) {
                void* ptype = il2cpp_method_get_param(m, 0);
                if (ptype) {
                    char* tname = il2cpp_type_get_name(ptype);
                    if (tname && strstr(tname, firstParamSubstr)) return m;
                }
            }
        }
        if (!il2cpp_class_get_parent) break;
        cur = il2cpp_class_get_parent(cur);
    }
    return nullptr;
}

void* MethodPtr(void* mi) {
    return mi ? *(void**)mi : nullptr;
}

void* FindField(void* klass, const char* name) {
    if (!klass || !il2cpp_class_get_field_from_name) return nullptr;
    void* cur = klass;
    while (cur) {
        void* f = il2cpp_class_get_field_from_name(cur, name);
        if (f) return f;
        if (!il2cpp_class_get_parent) break;
        cur = il2cpp_class_get_parent(cur);
    }
    return nullptr;
}

size_t FieldOffset(void* klass, const char* name) {
    if (!klass || !il2cpp_class_get_field_from_name || !il2cpp_field_get_offset) return 0;
    void* cur = klass;
    while (cur) {
        void* f = il2cpp_class_get_field_from_name(cur, name);
        if (f) return (size_t)il2cpp_field_get_offset(f);
        if (!il2cpp_class_get_parent) break;
        cur = il2cpp_class_get_parent(cur);
    }
    return 0;
}

static bool s_hookBatching = false;
static int  s_hookBatchCount = 0;

void BeginHookBatch() {
    s_hookBatching = true;
    s_hookBatchCount = 0;
}

void EndHookBatch() {
    if (!s_hookBatching) return;
    s_hookBatching = false;
    MH_STATUS st = MH_ApplyQueued();
    Log("HookBatch: applied %d queued hooks -> %s", s_hookBatchCount, st == MH_OK ? "OK" : "FAILED");
    s_hookBatchCount = 0;
}

bool HookMethod(void* klass, const char* name, int argc, void* detour, void** orig) {
    void* mi = FindMethod(klass, name, argc, false);
    void* p = MethodPtr(mi);
    if (!p) {
        Log("HookMethod: method not found: %s/%d", name, argc);
        return false;
    }
    bool ok = false;
    if (MH_CreateHook(p, detour, orig) == MH_OK) {
        if (s_hookBatching) {
            ok = (MH_QueueEnableHook(p) == MH_OK);
            if (ok) ++s_hookBatchCount;
        } else {
            ok = (MH_EnableHook(p) == MH_OK);
        }
    }
    Log("HookMethod: %s/%d (%p) -> %s", name, argc, p, ok ? "OK" : "FAILED");
    return ok;
}

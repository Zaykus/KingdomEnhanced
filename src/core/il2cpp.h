#pragma once
#include <windows.h>
#include <cstdint>
#include <cstddef>
#include <vector>
#include <string>

// Common Unity Types
struct Vector2 { float x, y; };
struct Vector3 { float x, y, z; };
struct Vector4 { float x, y, z, w; };
struct Quaternion { float x, y, z, w; };
struct Color { float r, g, b, a; };

// Function Pointer Typedefs for IL2CPP C API
typedef void* (*t_domain_get)();
typedef void* (*t_thread_attach)(void*);
typedef void  (*t_thread_detach)(void*);
typedef void* (*t_domain_assembly_open)(void*, const char*);
typedef void* (*t_assembly_get_image)(void*);
typedef void* (*t_class_from_name)(void*, const char*, const char*);
typedef void* (*t_class_get_methods)(void*, void**);
typedef const char* (*t_method_get_name)(void*);
typedef unsigned (*t_method_get_param_count)(void*);
typedef bool (*t_method_is_generic)(void*);
typedef void* (*t_class_get_field_from_name)(void*, const char*);
typedef size_t (*t_field_get_offset)(void*);
typedef void (*t_field_static_get_value)(void* field, void* value);
typedef void (*t_field_static_set_value)(void* field, void* value);
typedef void* (*t_string_new)(const char*);
typedef unsigned (*t_array_length)(void*);
typedef void* (*t_class_get_type)(void*);
typedef void* (*t_type_get_object)(void*);
typedef int (*t_il2cpp_init)(const char*);
typedef void* (*t_method_get_param)(void* method, uint32_t index);
typedef const char* (*t_method_get_param_name)(void* method, uint32_t index);
typedef char* (*t_type_get_name)(void* type);
typedef void* (*t_runtime_invoke)(void* method, void* obj, void** params, void** exc);
typedef void* (*t_object_unbox)(void* obj);
typedef void* (*t_object_new)(void* klass);
typedef void* (*t_class_get_parent)(void* klass);

extern t_class_get_parent         il2cpp_class_get_parent;
extern t_domain_get               il2cpp_domain_get;
extern t_thread_attach            il2cpp_thread_attach;
extern t_thread_detach            il2cpp_thread_detach;
extern t_domain_assembly_open     il2cpp_domain_assembly_open;
extern t_runtime_invoke           il2cpp_runtime_invoke;
extern t_object_unbox             il2cpp_object_unbox;
extern t_object_new               il2cpp_object_new;

inline void EnsureAttached() {
    static thread_local void* s_attachedThread = nullptr;
    if (!s_attachedThread && il2cpp_domain_get && il2cpp_thread_attach) {
        void* domain = il2cpp_domain_get();
        if (domain) {
            s_attachedThread = il2cpp_thread_attach(domain);
        }
    }
}

extern t_assembly_get_image       il2cpp_assembly_get_image;
extern t_class_from_name          il2cpp_class_from_name;
extern t_class_get_methods        il2cpp_class_get_methods;
extern t_method_get_name          il2cpp_method_get_name;
extern t_method_get_param_count   il2cpp_method_get_param_count;
extern t_method_is_generic        il2cpp_method_is_generic;
extern t_method_get_param         il2cpp_method_get_param;
extern t_method_get_param_name    il2cpp_method_get_param_name;
extern t_type_get_name            il2cpp_type_get_name;
extern t_class_get_field_from_name il2cpp_class_get_field_from_name;
extern t_field_get_offset         il2cpp_field_get_offset;
extern t_field_static_get_value   il2cpp_field_static_get_value;
extern t_field_static_set_value   il2cpp_field_static_set_value;
extern t_string_new               il2cpp_string_new;
extern t_array_length             il2cpp_array_length;
extern t_class_get_type           il2cpp_class_get_type;
extern t_type_get_object          il2cpp_type_get_object;

// Unity Game Component Method Types
typedef void*   (*t_GetComponentObj)(void* self, const void* mi);
typedef Vector3 (*t_GetPosition)(void* self, const void* mi);
typedef void    (*t_SetPosition)(void* self, Vector3 pos, const void* mi);
typedef void*   (*t_FindObjectsOfTypeAll)(void* type, const void* mi);
typedef void*   (*t_GetComponentT)(void* go, void* type, const void* mi);
typedef bool    (*t_GetActiveInHierarchy)(void* go, const void* mi);
typedef void*   (*t_SpawnGO)(void* prefab, Vector3 pos, Quaternion rot, void* parent,
                             bool allowInstantiate, bool allowCreatePool, bool assertNonNull, const void* mi);
typedef void    (*t_set_lockState)(int lockMode, const void* mi);
typedef void    (*t_set_visible)(bool visible, const void* mi);
typedef void*   (*t_Camera_get_main)(const void* mi);
typedef Vector3 (*t_Camera_WorldToScreenPoint)(void* cam, Vector3 pos, const void* mi);
typedef bool    (*t_IsNativeObjectAlive)(void* obj, const void* mi);
typedef bool    (*t_op_Implicit)(void* obj, const void* mi);

extern t_GetComponentObj fn_get_gameObject;
extern t_GetComponentObj fn_get_transform;
extern t_GetComponentObj fn_go_get_transform;
extern t_GetPosition     fn_get_position;
extern t_SetPosition     fn_set_position;
extern t_FindObjectsOfTypeAll fn_FindAll;
extern t_GetComponentT  fn_GetComponent;
extern t_GetActiveInHierarchy fn_ActiveInHier;
extern t_SpawnGO        fn_SpawnGO;
extern t_set_lockState  fn_set_lockState;
extern t_set_visible    fn_set_visible;
extern t_Camera_get_main fn_Camera_get_main;
extern t_Camera_WorldToScreenPoint fn_Camera_WorldToScreenPoint;
extern t_IsNativeObjectAlive fn_IsNativeObjectAlive;
extern t_op_Implicit         fn_op_Implicit;

extern void *mi_get_gameObject, *mi_get_transform, *mi_go_get_transform, *mi_get_position, *mi_set_position, *mi_FindAll, *mi_GetComponent, *mi_ActiveInHier, *mi_SpawnGO;
extern void *mi_set_lockState, *mi_set_visible;
extern void *mi_Camera_get_main, *mi_Camera_WorldToScreenPoint;
extern void *mi_IsNativeObjectAlive, *mi_op_Implicit;



// Core Log Functions & Buffer
enum class LogType { Info, Action, Success, Error, Verbose };
struct LogMessage {
    char time[16];
    LogType type;
    char text[512];
};

// On-Screen Toast Notifications
struct ToastNotification {
    char action[96];
    char text[512];
    LogType type;
    ULONGLONG timestampMs;
    float durationSec;
};

void Log(const char* fmt, ...);
void LogVerbose(const char* category, const char* fmt, ...);
void LogAction(const char* action, LogType type, const char* fmt, ...);
void LogAction(const char* action, bool success, const char* fmt, ...);
std::vector<LogMessage> GetLogBufferCopy();
void ClearLogBuffer();
const char* GetLogFilePath();

void AddToast(const char* action, LogType type, const char* fmt, ...);
bool HasActiveToasts();
std::vector<ToastNotification> GetActiveToasts();

// Reflection & Hooking Utilities
bool InitIL2CPP(HMODULE ga);
void* FindClass(const char* assemblyName, const char* namespaze, const char* className);
void* FindMethod(void* klass, const char* name, int argc, bool allowGeneric = false);
void* FindMethodByParam(void* klass, const char* name, int argc, const char* firstParamSubstr);
void* MethodPtr(void* mi);
size_t FieldOffset(void* klass, const char* name);
void* FindField(void* klass, const char* name);
void BeginHookBatch();
void EndHookBatch();
bool HookMethod(void* klass, const char* name, int argc, void* detour, void** orig);

// Generic IL2CPP Field Access Template Helpers
template<typename T>
inline T GetField(void* obj, size_t offset) {
    if (!obj || offset == 0) return T{};
    return *(T*)((char*)obj + offset);
}

template<typename T>
inline void SetField(void* obj, size_t offset, T value) {
    if (!obj || offset == 0) return;
    *(T*)((char*)obj + offset) = value;
}

inline bool IsValidUserPointer(const void* p) {
    uintptr_t u = (uintptr_t)p;
    return u >= 0x10000ULL && u <= 0x00007FFFFFFEFFFFULL && (u & 0x7) == 0;
}

inline bool IsMemoryReadable(const void* p, size_t size = 8) {
    if (!p || (uintptr_t)p < 0x10000) return false;
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery(p, &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    DWORD mask = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    return (mbi.Protect & mask) != 0;
}

inline bool IsUnityObjectAlive(void* obj) {
    if (!IsValidUserPointer(obj)) return false;
    void* klass = *(void**)obj;
    if (!IsValidUserPointer(klass)) return false;
    void* nativePtr = *(void**)((char*)obj + 0x10);
    if (!IsValidUserPointer(nativePtr)) return false;
    void* vtable = *(void**)nativePtr;
    if (!IsValidUserPointer(vtable)) return false;

    // Query Unity engine's native alive state
    if (fn_IsNativeObjectAlive && mi_IsNativeObjectAlive) {
        return fn_IsNativeObjectAlive(obj, mi_IsNativeObjectAlive);
    }
    if (fn_op_Implicit && mi_op_Implicit) {
        return fn_op_Implicit(obj, mi_op_Implicit);
    }

    return true;
}

#include <mod/amlmod.h>
#include <android/log.h>
#include <dlfcn.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

AML_PLUGIN_ID("aryanx.gtasa.aliveworld", "AliveWorld", "1.2.6-Phase1", "AryanX")

static FILE* g_log1 = nullptr;
static FILE* g_log2 = nullptr;
static bool g_enabled = true;
static bool g_parkour = true;
static float g_chance = 0.25f;
static int g_cooldownMs = 7000;
static int g_checkIntervalMs = 1500;
static std::vector<int> g_whitelist;

static void LogMsg(const char* tag, const char* fmt, ...) {
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    __android_log_print(ANDROID_LOG_INFO, "AliveWorld", "[%s] %s", tag, buf);
    if (g_log1) {
        fprintf(g_log1, "[%s] %s\n", tag, buf);
        fflush(g_log1);
    }
    if (g_log2) {
        fprintf(g_log2, "[%s] %s\n", tag, buf);
        fflush(g_log2);
    }
}

static void TrimLine(std::string& s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    s.erase(0, i);
}

static void LoadConfig() {
    const char* cfgPath = "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/configs/AliveWorld.ini";
    FILE* f = fopen(cfgPath, "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            std::string s(line);
            TrimLine(s);
            if (s.empty() || s[0] == ';' || s[0] == '#' || s[0] == '[') continue;
            auto eq = s.find('=');
            if (eq == std::string::npos) continue;
            std::string k = s.substr(0, eq);
            std::string v = s.substr(eq + 1);
            TrimLine(k); TrimLine(v);
            if (k == "Enabled") g_enabled = (atoi(v.c_str()) != 0);
            else if (k == "ParkourEnabled") g_parkour = (atoi(v.c_str()) != 0);
            else if (k == "TriggerChance") g_chance = (float)atof(v.c_str());
            else if (k == "CooldownMs") g_cooldownMs = atoi(v.c_str());
            else if (k == "CheckIntervalMs") g_checkIntervalMs = atoi(v.c_str());
        }
        fclose(f);
    }

    const char* pedPath = "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/configs/alive_peds.txt";
    FILE* pf = fopen(pedPath, "r");
    g_whitelist.clear();
    if (pf) {
        char line[128];
        while (fgets(line, sizeof(line), pf)) {
            std::string s(line);
            TrimLine(s);
            if (s.empty() || s[0] == ';' || s[0] == '#') continue;
            int id = atoi(s.c_str());
            if (id > 0) g_whitelist.push_back(id);
        }
        fclose(pf);
    }
    LogMsg("CFG", "enabled=%d parkour=%d chance=%.2f cd=%d peds=%zu",
           g_enabled ? 1 : 0, g_parkour ? 1 : 0, g_chance, g_cooldownMs, g_whitelist.size());
}

using CTimerUpdateFn = void (*)();
static CTimerUpdateFn g_origTimerUpdate = nullptr;

static void Hooked_CTimer_Update() {
    if (g_origTimerUpdate) {
        g_origTimerUpdate();
    }
    static bool s_loggedTick = false;
    if (!s_loggedTick) {
        s_loggedTick = true;
        LogMsg("TICK", "CTimer::Update active safely");
    }
}

static void ResolveAmlIfNull() {
    if (aml) return;
    void* hAML = dlopen("libAML.so", RTLD_NOLOAD);
    if (!hAML) hAML = dlopen("libAML.so", RTLD_LAZY);
    if (hAML) {
        void** pAmlSym = (void**)dlsym(hAML, "aml");
        if (pAmlSym && *pAmlSym) {
            aml = *pAmlSym;
        }
    }
}

ONMODLOAD() {
    g_log1 = fopen("/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/configs/AliveWorld.log", "w");
    g_log2 = fopen("/storage/emulated/0/AliveWorld.log", "w");
    ResolveAmlIfNull();
    LogMsg("INIT", "=== AliveWorld v1.2.6-Phase1 Started | aml=%p | log1=%p | log2=%p ===", aml, g_log1, g_log2);
    LoadConfig();

    void* hGTASA = dlopen("libGTASA.so", RTLD_NOLOAD);
    if (!hGTASA) hGTASA = dlopen("libGTASA.so", RTLD_LAZY);
    LogMsg("INFO", "hGTASA=%p", hGTASA);

    void* symTimerUpdate = hGTASA ? dlsym(hGTASA, "_ZN6CTimer6UpdateEv") : nullptr;
    LogMsg("INFO", "symTimerUpdate=%p", symTimerUpdate);

    if (symTimerUpdate && aml) {
        auto* api = reinterpret_cast<IAML*>(aml);
        void* origPtr = nullptr;
        bool ok = false;
        if (api->Hook) {
            ok = api->Hook(hGTASA, symTimerUpdate, (void*)&Hooked_CTimer_Update, &origPtr);
        }
        g_origTimerUpdate = reinterpret_cast<CTimerUpdateFn>(origPtr);
        LogMsg("HOOK", "CTimer::Update hooked=%d | orig=%p", ok ? 1 : 0, g_origTimerUpdate);
    }
}

extern "C" __attribute__((constructor)) void AliveWorld_Ctor() {
    if (!g_log2) {
        g_log2 = fopen("/storage/emulated/0/AliveWorld.log", "a");
    }
    if (g_log2) {
        fprintf(g_log2, "[CTOR] libAliveWorld.so mapped into process\n");
        fflush(g_log2);
    }
    __android_log_print(ANDROID_LOG_INFO, "AliveWorld", "[CTOR] libAliveWorld.so mapped into process");
}

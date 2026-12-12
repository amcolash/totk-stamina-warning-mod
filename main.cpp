#include <stdint.h>
#include <stddef.h>

// ---- TotK 1.4.3 main offsets (verified in-game) ----
static constexpr uintptr_t kHookSiteOffset       = 0x004ccbc0; // ldr s0, [x20, #0x13ec]
static constexpr uint32_t  kExpectedOriginalWord = 0xbd53ee80;

static constexpr uintptr_t kGaugeHookSiteOffset  = 0x00ba78a8; // ldr x0, [x20, #0x28] (right after Pa_StaminaGauge_00::init)
static constexpr uint32_t  kExpectedGaugeWord    = 0xf9401680;

static constexpr uintptr_t kCalcMtxHookOffset    = 0x00026a6c; // ldr x0, [x21, #0x18] (eui::Layout::CalculateMtx, after Animate, before root->Calculate)
static constexpr uint32_t  kExpectedCalcMtxWord  = 0xf9400ea0;

static constexpr uintptr_t kStartSoundGlobalOff  = 0x029192c8; // global startSound(SafeString*) -> x8 SoundHandle
static constexpr uintptr_t kRumbleInstanceOff    = 0x03adc678; // RumbleModule* sInstance
static constexpr uintptr_t kRumblePlayOff        = 0x02b6bb6c; // RumbleModule::play(this, &name, 0, -1, 1, delay, power)

// Player struct offsets
static constexpr uintptr_t kOffFlagsAd8          = 0x0ad8;     // bits 16..19 (0xF0000): swim sub-states
static constexpr uintptr_t kOffFlagsAe4          = 0x0ae4;     // bit 1 (0x2): airborne
static constexpr uintptr_t kOffFlagsAe8          = 0x0ae8;     // bit 4 (0x10): swimming; bits 14..15 (0xC000): climbing
static constexpr uintptr_t kPlayerActorOff       = 0x0018;     // PlayerActor*
static constexpr uintptr_t kActorCompTableOff    = 0x0228;     // component table
static constexpr uintptr_t kCompASHolderOff      = 0x0040;     // AS holder
static constexpr uintptr_t kOffActionIdx0        = 0x0b64;     // current action slot 0
static constexpr uintptr_t kOffActionIdx1        = 0x0b68;     // current action slot 1 (ParasailGlide / ParaEquipOn)
static constexpr uintptr_t kOffStaminaNormal     = 0x13ec;     // float, 1000.0f per wheel
static constexpr uintptr_t kOffStaminaExtra      = 0x13f0;     // float, yellow extra stamina

// Pa_StaminaGauge_00 & nn::ui2d::Pane / Material offsets (verified in 1.4.3)
static constexpr uintptr_t kHudStaminaGaugeOff   = 0x01b0;     // Pa_StaminaGauge_00*
static constexpr uintptr_t kGaugeLayoutOff       = 0x0020;     // eui::Layout*
static constexpr uintptr_t kLayoutRootPaneOff    = 0x0018;     // nn::ui2d::Pane*
static constexpr uintptr_t kPaneChildListOff     = 0x0020;     // intrusive list sentinel (first = +0x28, next = node+0x08, pane = node-0x08)
static constexpr uintptr_t kPaneScaleXOff        = 0x0048;     // default float scale.x (y at +4)
static constexpr uintptr_t kPaneGetMatCntVtblOff = 0x0050;     // virtual uint8_t Pane::GetMaterialCount()
static constexpr uintptr_t kPaneGetMatVtblOff    = 0x0058;     // virtual Material* Pane::GetMaterial(int idx)
static constexpr uintptr_t kMatBlackColorOff     = 0x0008;     // uint32_t RGBA8888 when (mat+0x49 & 0x20) == 0
static constexpr uintptr_t kMatWhiteColorOff     = 0x000c;     // uint32_t RGBA8888 when (mat+0x49 & 0x20) == 0
static constexpr uintptr_t kMatExtColorsPtrOff   = 0x0008;     // float[8]* when (mat+0x49 & 0x20) != 0 (black at +0x00, white at +0x10)
static constexpr uintptr_t kMatNamePtrOff        = 0x0028;     // const char* Material::mName (verified in Pane::FindMaterialByName @ 0x10d7088)
static constexpr uintptr_t kMatFlagsOff          = 0x0049;     // bit 5 (0x20): extended float colors

// Bright warning yellow (RGBA8888 little-endian: R=255, G=230, B=40; alpha preserved)
static constexpr uint32_t  kYellowRGB            = 0x0028E6FFu;

// Default threshold (1 wheel = 1000.0f -> 1/4 = 250.0f)
// Live-configurable via <profile>/sdcard/StaminaWarning.txt (1/8, 1/4, 3/8, 1/2, or 5..95%)
static constexpr float kDefaultDingThreshold     = 250.0f;
static constexpr float kResetHysteresis          = 25.0f;
static constexpr int   kConfigPollFrames         = 120;        // re-check config every ~2s at 60 FPS

// Double-beat visual pulse (~0.60s at 60 FPS):
//   Beat 1 (frames 0..17):  1.0x -> 1.65x -> 1.0x + Large rumble + yellow material tint
//   Beat 2 (frames 18..35): 1.0x -> 1.45x -> 1.0x + Large rumble + yellow material tint
static constexpr int   kPulseBeatFrames          = 18;
static constexpr int   kPulseTotalFrames         = kPulseBeatFrames * 2;
static constexpr float kPulseBeat1Add            = 0.65f;
static constexpr float kPulseBeat2Add            = 0.45f;

static const char kSoundName[]  = "mc_HeartAlert_L";
static const char kRumbleName[] = "Large";
static const char kSdMount[]    = "stmwarn";
static const char kConfigPath[] = "stmwarn:/StaminaWarning.txt";
static const char kDefaultConfigText[] =
    "# StaminaWarning config (reloaded live every ~2s)\n"
    "# Presets: 1/8, 1/4, 3/8, 1/2 (or integer percent 5..95)\n"
    "threshold = 1/4\n";

// ---- nn::fs host filesystem imports (all in totk-pc-recomp REACH_IMPORTS / HOST_FS) ----
namespace nn::fs {
    struct FileHandle {
        void* handle;
    };
    struct WriteOption {
        int flags;
    };
    uint32_t MountSdCard(const char* name);
    uint32_t CreateFile(const char* path, long size);
    uint32_t OpenFile(FileHandle* out_handle, const char* path, int mode);
    uint32_t ReadFile(unsigned long* out_read, FileHandle handle, long offset, void* buffer, unsigned long size);
    uint32_t WriteFile(FileHandle handle, long offset, const void* buffer, unsigned long size, const WriteOption& option);
    void     CloseFile(FileHandle handle);
}

// ---- Saved Material state for clean restore after yellow pulse ----
static constexpr int kMaxSavedMats = 8;
struct SavedMaterial {
    uintptr_t mat;
    bool      is_ext;
    uint32_t  black_rgba;
    uint32_t  white_rgba;
    float     ext_black[4];
    float     ext_white[4];
};

// ---- Runtime state (.bss / .data) ----
static uintptr_t     g_main_base         = 0;
static uintptr_t     g_stamina_pane      = 0;
static uintptr_t     g_scale_x_off       = kPaneScaleXOff;
static float         g_ding_threshold    = kDefaultDingThreshold;
static bool          g_sd_mounted        = false;
static bool          g_tried_create      = false;
static int           g_config_countdown  = 0;
static bool          g_dinged            = false;
static int           g_pulse_frames      = 0;
static bool          g_mat_saved         = false;
static int           g_saved_mat_count   = 0;
static SavedMaterial g_saved_mats[kMaxSavedMats];

// ---- Horizon SVC wrappers (only ALLOWED_SVCS) ----
struct MemoryInfo {
    uint64_t addr;
    uint64_t size;
    uint32_t type;
    uint32_t attr;
    uint32_t perm;
    uint32_t ipc_refcount;
    uint32_t device_refcount;
    uint32_t padding;
};

static inline uint32_t svcQueryMemory(MemoryInfo* out_info, uint32_t* out_pageinfo, uint64_t addr) {
    register uint64_t x0 __asm__("x0") = reinterpret_cast<uint64_t>(out_info);
    register uint64_t x1 __asm__("x1") = reinterpret_cast<uint64_t>(out_pageinfo);
    register uint64_t x2 __asm__("x2") = addr;
    __asm__ volatile("svc #0x06" : "+r"(x0), "+r"(x1) : "r"(x2) : "x3", "x4", "x5", "x6", "x7", "memory");
    *out_pageinfo = static_cast<uint32_t>(x1);
    return static_cast<uint32_t>(x0);
}

static inline uint32_t svcGetInfo(uint64_t* out_val, uint32_t id0, uint32_t handle, uint64_t id1) {
    register uint64_t x0 __asm__("x0") = 0;
    register uint64_t x1 __asm__("x1") = id0;
    register uint64_t x2 __asm__("x2") = handle;
    register uint64_t x3 __asm__("x3") = id1;
    __asm__ volatile("svc #0x29" : "+r"(x0), "+r"(x1) : "r"(x2), "r"(x3) : "x4", "x5", "x6", "x7", "memory");
    *out_val = x1;
    return static_cast<uint32_t>(x0);
}

static inline uint32_t svcMapProcessMemory(uint64_t dst, uint32_t proc_handle, uint64_t src, uint64_t size) {
    register uint64_t x0 __asm__("x0") = dst;
    register uint64_t x1 __asm__("x1") = proc_handle;
    register uint64_t x2 __asm__("x2") = src;
    register uint64_t x3 __asm__("x3") = size;
    __asm__ volatile("svc #0x74" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "x4", "x5", "x6", "x7", "memory");
    return static_cast<uint32_t>(x0);
}

static inline uint32_t svcUnmapProcessMemory(uint64_t dst, uint32_t proc_handle, uint64_t src, uint64_t size) {
    register uint64_t x0 __asm__("x0") = dst;
    register uint64_t x1 __asm__("x1") = proc_handle;
    register uint64_t x2 __asm__("x2") = src;
    register uint64_t x3 __asm__("x3") = size;
    __asm__ volatile("svc #0x75" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "x4", "x5", "x6", "x7", "memory");
    return static_cast<uint32_t>(x0);
}

// ---- Inline hook callbacks ----
struct alignas(16) QReg {
    uint64_t lo;
    uint64_t hi;
};

struct InlineFloatCtx {
    QReg     q[32];  // 0x000..0x1FF
    uint64_t x[30];  // 0x200..0x2EF
};

static inline void PlayGlobalSound(const char* name) {
    uintptr_t fn_addr = g_main_base + kStartSoundGlobalOff;
    const char* safe_str = name;
    uint64_t out_handle = 0;

    register uint64_t x0 __asm__("x0") = reinterpret_cast<uint64_t>(&safe_str);
    register uint64_t x8 __asm__("x8") = reinterpret_cast<uint64_t>(&out_handle);
    register uint64_t x9 __asm__("x9") = fn_addr;
    __asm__ volatile(
        "blr %[fn]\n"
        : "+r"(x0), "+r"(x8)
        : [fn] "r"(x9)
        : "x1", "x2", "x3", "x4", "x5", "x6", "x7",
          "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x30",
          "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
          "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
          "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31",
          "cc", "memory"
    );
}

static inline void PlayRumble(const char* preset, float delay, float power) {
    uintptr_t rumble_mgr = *reinterpret_cast<const uintptr_t*>(g_main_base + kRumbleInstanceOff);
    if (!rumble_mgr) {
        return;
    }
    uintptr_t fn_addr = g_main_base + kRumblePlayOff;
    const char* safe_str = preset;

    register uint64_t x0 __asm__("x0") = rumble_mgr;
    register uint64_t x1 __asm__("x1") = reinterpret_cast<uint64_t>(&safe_str);
    register uint64_t x2 __asm__("x2") = 0;
    register uint64_t x3 __asm__("x3") = 0xFFFFFFFFULL; // -1
    register uint64_t x4 __asm__("x4") = 1;
    register float    s0 __asm__("s0") = delay;
    register float    s1 __asm__("s1") = power;
    register uint64_t x9 __asm__("x9") = fn_addr;
    __asm__ volatile(
        "blr %[fn]\n"
        : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+w"(s0), "+w"(s1)
        : [fn] "r"(x9)
        : "x5", "x6", "x7", "x8",
          "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x30",
          "v2", "v3", "v4", "v5", "v6", "v7",
          "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
          "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31",
          "cc", "memory"
    );
}

static inline uint64_t CallVTableRet0(uintptr_t obj, uintptr_t vtbl_off) {
    if (!obj) return 0;
    uintptr_t vtbl = *reinterpret_cast<const uintptr_t*>(obj);
    if (!vtbl) return 0;
    uintptr_t fn_addr = *reinterpret_cast<const uintptr_t*>(vtbl + vtbl_off);
    if (!fn_addr) return 0;

    register uint64_t x0 __asm__("x0") = obj;
    register uint64_t x9 __asm__("x9") = fn_addr;
    __asm__ volatile(
        "blr %[fn]\n"
        : "+r"(x0)
        : [fn] "r"(x9)
        : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8",
          "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x30",
          "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
          "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
          "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31",
          "cc", "memory"
    );
    return x0;
}

static inline uint64_t CallVTableRet1(uintptr_t obj, uintptr_t vtbl_off, uint64_t arg1) {
    if (!obj) return 0;
    uintptr_t vtbl = *reinterpret_cast<const uintptr_t*>(obj);
    if (!vtbl) return 0;
    uintptr_t fn_addr = *reinterpret_cast<const uintptr_t*>(vtbl + vtbl_off);
    if (!fn_addr) return 0;

    register uint64_t x0 __asm__("x0") = obj;
    register uint64_t x1 __asm__("x1") = arg1;
    register uint64_t x9 __asm__("x9") = fn_addr;
    __asm__ volatile(
        "blr %[fn]\n"
        : "+r"(x0), "+r"(x1)
        : [fn] "r"(x9)
        : "x2", "x3", "x4", "x5", "x6", "x7", "x8",
          "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x30",
          "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
          "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
          "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31",
          "cc", "memory"
    );
    return x0;
}

static inline bool StartsWith(const char* s, const char* prefix) {
    if (!s) return false;
    while (*prefix) {
        if (*s++ != *prefix++) return false;
    }
    return true;
}

static void CollectGaugeMainMaterials(uintptr_t pane, int depth) {
    if (!pane || depth > 8 || g_saved_mat_count >= kMaxSavedMats) {
        return;
    }

    uint64_t mat_cnt = CallVTableRet0(pane, kPaneGetMatCntVtblOff) & 0xFFu;
    for (uint64_t i = 0; i < mat_cnt && g_saved_mat_count < kMaxSavedMats; ++i) {
        uintptr_t mat = static_cast<uintptr_t>(CallVTableRet1(pane, kPaneGetMatVtblOff, i));
        if (!mat) continue;

        // Only target the green stamina ring wheels (P_GaugeMain_00..02), leaving P_BaseGauge untouched
        const char* mname = *reinterpret_cast<const char* const*>(mat + kMatNamePtrOff);
        if (!StartsWith(mname, "P_GaugeMain_")) continue;

        bool dup = false;
        for (int j = 0; j < g_saved_mat_count; ++j) {
            if (g_saved_mats[j].mat == mat) { dup = true; break; }
        }
        if (dup) continue;

        SavedMaterial& sm = g_saved_mats[g_saved_mat_count++];
        sm.mat = mat;
        uint8_t flags = *reinterpret_cast<const uint8_t*>(mat + kMatFlagsOff);
        sm.is_ext = (flags & 0x20u) != 0;
        if (sm.is_ext) {
            uintptr_t ext = *reinterpret_cast<const uintptr_t*>(mat + kMatExtColorsPtrOff);
            if (ext) {
                const float* b = reinterpret_cast<const float*>(ext + 0x00);
                const float* w = reinterpret_cast<const float*>(ext + 0x10);
                for (int c = 0; c < 4; ++c) {
                    sm.ext_black[c] = b[c];
                    sm.ext_white[c] = w[c];
                }
            } else {
                --g_saved_mat_count;
            }
        } else {
            sm.black_rgba = *reinterpret_cast<const uint32_t*>(mat + kMatBlackColorOff);
            sm.white_rgba = *reinterpret_cast<const uint32_t*>(mat + kMatWhiteColorOff);
        }
    }

    uintptr_t sentinel = pane + kPaneChildListOff;
    uintptr_t node = *reinterpret_cast<const uintptr_t*>(pane + kPaneChildListOff + 8);
    for (int guard = 0; node && node != sentinel && guard < 64; ++guard) {
        uintptr_t child = node - 0x08;
        CollectGaugeMainMaterials(child, depth + 1);
        node = *reinterpret_cast<const uintptr_t*>(node + 0x08);
    }
}

static inline void ApplyYellowToSavedMaterials() {
    for (int i = 0; i < g_saved_mat_count; ++i) {
        const SavedMaterial& sm = g_saved_mats[i];
        if (sm.is_ext) {
            uintptr_t ext = *reinterpret_cast<const uintptr_t*>(sm.mat + kMatExtColorsPtrOff);
            if (ext) {
                float* b = reinterpret_cast<float*>(ext + 0x00);
                float* w = reinterpret_cast<float*>(ext + 0x10);
                b[0] = 1.0f; b[1] = 0.90f; b[2] = 0.16f;
                w[0] = 1.0f; w[1] = 0.90f; w[2] = 0.16f;
            }
        } else {
            uint32_t cur_b = *reinterpret_cast<const uint32_t*>(sm.mat + kMatBlackColorOff);
            uint32_t cur_w = *reinterpret_cast<const uint32_t*>(sm.mat + kMatWhiteColorOff);
            *reinterpret_cast<uint32_t*>(sm.mat + kMatBlackColorOff) = (cur_b & 0xFF000000u) | kYellowRGB;
            *reinterpret_cast<uint32_t*>(sm.mat + kMatWhiteColorOff) = (cur_w & 0xFF000000u) | kYellowRGB;
        }
    }
}

static inline void RestoreSavedMaterials() {
    for (int i = 0; i < g_saved_mat_count; ++i) {
        const SavedMaterial& sm = g_saved_mats[i];
        if (sm.is_ext) {
            uintptr_t ext = *reinterpret_cast<const uintptr_t*>(sm.mat + kMatExtColorsPtrOff);
            if (ext) {
                float* b = reinterpret_cast<float*>(ext + 0x00);
                float* w = reinterpret_cast<float*>(ext + 0x10);
                for (int c = 0; c < 4; ++c) {
                    b[c] = sm.ext_black[c];
                    w[c] = sm.ext_white[c];
                }
            }
        } else {
            *reinterpret_cast<uint32_t*>(sm.mat + kMatBlackColorOff) = sm.black_rgba;
            *reinterpret_cast<uint32_t*>(sm.mat + kMatWhiteColorOff) = sm.white_rgba;
        }
    }
    g_mat_saved = false;
    g_saved_mat_count = 0;
}

static inline void UpdateStaminaVisuals() {
    if (g_pulse_frames <= 0) {
        return;
    }
    int elapsed = kPulseTotalFrames - g_pulse_frames;
    --g_pulse_frames;

    // Trigger second tactile rumble beat at the start of beat 2
    if (elapsed == kPulseBeatFrames) {
        PlayRumble(kRumbleName, 0.0f, 1.5f);
    }

    // Double-beat scale pulse on Pa_StaminaGauge_00's root pane
    if (g_stamina_pane) {
        float scale = 1.0f;
        if (g_pulse_frames > 0) {
            int local_f = (elapsed < kPulseBeatFrames) ? elapsed : (elapsed - kPulseBeatFrames);
            float peak  = (elapsed < kPulseBeatFrames) ? kPulseBeat1Add : kPulseBeat2Add;
            float t     = static_cast<float>(local_f) / static_cast<float>(kPulseBeatFrames);
            float bump  = 4.0f * t * (1.0f - t);
            scale = 1.0f + peak * bump;
        }
        *reinterpret_cast<float*>(g_stamina_pane + g_scale_x_off)     = scale;
        *reinterpret_cast<float*>(g_stamina_pane + g_scale_x_off + 4) = scale;
    }
}

extern "C" void ApplyMaterialTintCallback(InlineFloatCtx*) {
    if (g_pulse_frames <= 0) {
        if (g_mat_saved) {
            RestoreSavedMaterials();
        }
        return;
    }
    if (!g_mat_saved && g_stamina_pane) {
        g_saved_mat_count = 0;
        CollectGaugeMainMaterials(g_stamina_pane, 0);
        g_mat_saved = (g_saved_mat_count > 0);
    }
    if (g_mat_saved) {
        ApplyYellowToSavedMaterials();
    }
}

extern "C" void CaptureStaminaGaugeCallback(InlineFloatCtx* ctx) {
    uintptr_t hud = static_cast<uintptr_t>(ctx->x[20]);
    if (!hud) {
        return;
    }
    uintptr_t gauge = *reinterpret_cast<const uintptr_t*>(hud + kHudStaminaGaugeOff);
    if (!gauge) {
        return;
    }

    uintptr_t layout = *reinterpret_cast<const uintptr_t*>(gauge + kGaugeLayoutOff);
    if (!layout) {
        return;
    }
    uintptr_t pane = *reinterpret_cast<const uintptr_t*>(layout + kLayoutRootPaneOff);
    if (!pane) {
        return;
    }
    g_stamina_pane = pane;
    g_mat_saved = false;
    g_saved_mat_count = 0;

    // Auto-locate the (1.0f, 1.0f) mScale pair in nn::ui2d::Pane (+0x38..+0x54)
    uintptr_t found_off = kPaneScaleXOff;
    for (uintptr_t off = 0x38; off <= 0x54; off += 4) {
        uint32_t a = *reinterpret_cast<const uint32_t*>(pane + off);
        uint32_t b = *reinterpret_cast<const uint32_t*>(pane + off + 4);
        if (a == 0x3f800000u && b == 0x3f800000u) {
            found_off = off;
            break;
        }
    }
    g_scale_x_off = found_off;
}

static inline void PollConfigFile() {
    if (g_config_countdown > 0) {
        --g_config_countdown;
        return;
    }
    g_config_countdown = kConfigPollFrames;

    if (!g_sd_mounted) {
        nn::fs::MountSdCard(kSdMount);
        g_sd_mounted = true;
    }

    nn::fs::FileHandle fh{nullptr};
    if (nn::fs::OpenFile(&fh, kConfigPath, 1 /* OpenMode_Read */) != 0) {
        if (!g_tried_create) {
            g_tried_create = true;
            constexpr unsigned long len = sizeof(kDefaultConfigText) - 1;
            if (nn::fs::CreateFile(kConfigPath, static_cast<long>(len)) == 0) {
                nn::fs::FileHandle wfh{nullptr};
                if (nn::fs::OpenFile(&wfh, kConfigPath, 2 /* OpenMode_Write */) == 0) {
                    nn::fs::WriteOption opt{1 /* Flush */};
                    nn::fs::WriteFile(wfh, 0, kDefaultConfigText, len, opt);
                    nn::fs::CloseFile(wfh);
                }
            }
        }
        return;
    }

    char buf[1024];
    unsigned long bytes_read = 0;
    uint32_t rc = nn::fs::ReadFile(&bytes_read, fh, 0, buf, sizeof(buf) - 1);
    nn::fs::CloseFile(fh);
    if (rc != 0 || bytes_read == 0) {
        return;
    }
    buf[bytes_read] = '\0';

    // Scan lines for: threshold = 1/8 | 1/4 | 3/8 | 1/2 | <percent 5..95>
    // (also accepts a bare value like "1/2" or "50" without "threshold =")
    const char* p = buf;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (!*p) break;
        if (*p == '#' || *p == ';') {
            while (*p && *p != '\n') ++p;
            continue;
        }
        const char* v = p;
        static const char kKey[] = "threshold";
        bool match = true;
        for (int i = 0; kKey[i]; ++i) {
            char c = v[i];
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            if (c != kKey[i]) { match = false; break; }
        }
        if (match) {
            v += 9;
            while (*v == ' ' || *v == '\t' || *v == '=' || *v == ':') ++v;
        }

        float parsed = 0.0f;
        if (v[0] == '1' && v[1] == '/' && v[2] == '8') {
            parsed = 125.0f;
        } else if (v[0] == '1' && v[1] == '/' && v[2] == '4') {
            parsed = 250.0f;
        } else if (v[0] == '3' && v[1] == '/' && v[2] == '8') {
            parsed = 375.0f;
        } else if (v[0] == '1' && v[1] == '/' && v[2] == '2') {
            parsed = 500.0f;
        } else if (v[0] >= '0' && v[0] <= '9') {
            int pct = 0;
            while (*v >= '0' && *v <= '9') {
                pct = pct * 10 + (*v - '0');
                ++v;
            }
            if (pct >= 5 && pct <= 95) {
                parsed = static_cast<float>(pct) * 10.0f;
            }
        }
        if (parsed > 0.0f) {
            g_ding_threshold = parsed;
            break;
        }
        while (*p && *p != '\n') ++p;
    }
}

static bool IsGlidingAction(uintptr_t player) {
    uintptr_t actor = *reinterpret_cast<const uintptr_t*>(player + kPlayerActorOff);
    if (!actor) return false;
    uintptr_t comp = *reinterpret_cast<const uintptr_t*>(actor + kActorCompTableOff);
    if (!comp) return false;
    uintptr_t holder = *reinterpret_cast<const uintptr_t*>(comp + kCompASHolderOff);
    if (!holder) return false;
    uintptr_t p24 = *reinterpret_cast<const uintptr_t*>(holder + 0x18);
    if (!p24) return false;
    uintptr_t as_list = *reinterpret_cast<const uintptr_t*>(p24 + 0x18);
    if (!as_list) return false;

    int32_t count = *reinterpret_cast<const int32_t*>(as_list + 0x18);
    uintptr_t arr = *reinterpret_cast<const uintptr_t*>(as_list + 0x20);
    if (!arr || count <= 0) return false;

    const uintptr_t slot_offs[2] = { kOffActionIdx0, kOffActionIdx1 };
    for (uintptr_t off : slot_offs) {
        int32_t idx = *reinterpret_cast<const int32_t*>(player + off);
        if (idx >= 0 && idx < count) {
            uintptr_t entry = *reinterpret_cast<const uintptr_t*>(arr + static_cast<uintptr_t>(idx) * 0x48);
            if (!entry) continue;
            const char* name = *reinterpret_cast<const char* const*>(entry + 0x10);
            if (name && (StartsWith(name, "Parasail") || StartsWith(name, "ParaEquipOn"))) {
                return true;
            }
        }
    }
    return false;
}

extern "C" void StaminaWarningCallback(InlineFloatCtx* ctx) {
    UpdateStaminaVisuals();
    PollConfigFile();

    uintptr_t player = static_cast<uintptr_t>(ctx->x[20]);
    if (!player || !g_main_base) {
        return;
    }

    float normal = *reinterpret_cast<const float*>(player + kOffStaminaNormal);
    float extra  = *reinterpret_cast<const float*>(player + kOffStaminaExtra);
    float total  = normal + extra;

    float threshold = g_ding_threshold;
    if (total > threshold + kResetHysteresis) {
        g_dinged = false;
        return;
    }

    uint32_t f_ad8 = *reinterpret_cast<const uint32_t*>(player + kOffFlagsAd8);
    uint32_t f_ae4 = *reinterpret_cast<const uint32_t*>(player + kOffFlagsAe4);
    uint32_t f_ae8 = *reinterpret_cast<const uint32_t*>(player + kOffFlagsAe8);

    // Unsafe stamina-drain states:
    //   Swimming:    f_ae8 bit 4 (0x10) or f_ad8 bits 16..19 (0xF0000)
    //   Gliding:     f_ae4 bit 1 (0x2, airborne) AND current action is Parasail* / ParaEquipOn
    //   Climbing:    f_ae8 bits 14..15 (0xC000)
    bool is_swimming = ((f_ae8 & 0x00000010u) != 0) || ((f_ad8 & 0x000F0000u) != 0);
    bool is_gliding  = ((f_ae4 & 0x00000002u) != 0) && IsGlidingAction(player);
    bool is_climbing = (f_ae8 & 0x0000C000u) != 0;
    bool is_unsafe   = is_swimming || is_gliding || is_climbing;

    if (total > 0.0f && total <= threshold) {
        if (is_unsafe && !g_dinged) {
            g_dinged = true;
            PlayGlobalSound(kSoundName);
            PlayRumble(kRumbleName, 0.0f, 1.5f);
            g_pulse_frames = kPulseTotalFrames;
        }
    } else if (!is_unsafe && total > threshold) {
        g_dinged = false;
    }
}

// ---- Deterministic DT_INIT hook installer ----
extern "C" {
    extern char exl_inline_float_hook_impl[];
    extern uint32_t g_hook_pool[];
}

static inline uint32_t EncodeBranch(uintptr_t from, uintptr_t to, bool link) {
    int64_t delta = static_cast<int64_t>(to - from) >> 2;
    uint32_t op = link ? 0x94000000u : 0x14000000u;
    return op | (static_cast<uint32_t>(delta) & 0x03FFFFFFu);
}

static uintptr_t FindMainBase() {
    MemoryInfo info{};
    uint32_t pageinfo = 0;
    uint64_t addr = 0;
    for (int i = 0; i < 4096; ++i) {
        if (svcQueryMemory(&info, &pageinfo, addr) != 0) {
            break;
        }
        if (info.type == 3 && info.perm == 5 && info.size >= 0x1000000ULL) {
            uint32_t word = *reinterpret_cast<const uint32_t*>(info.addr + kHookSiteOffset);
            if (word == kExpectedOriginalWord) {
                return static_cast<uintptr_t>(info.addr);
            }
        }
        uint64_t next = info.addr + info.size;
        if (next <= addr) {
            break;
        }
        addr = next;
    }
    return 0;
}

static uint64_t FindFreeAliasPage(uint32_t proc_handle, uint64_t src_page) {
    uint64_t aslr_base = 0, aslr_size = 0;
    if (svcGetInfo(&aslr_base, 12, 0xFFFF8001u, 0) != 0) return 0;
    if (svcGetInfo(&aslr_size, 13, 0xFFFF8001u, 0) != 0) return 0;

    uint64_t addr = aslr_base;
    uint64_t end  = aslr_base + aslr_size;
    MemoryInfo info{};
    uint32_t pageinfo = 0;

    for (int i = 0; i < 4096 && addr < end; ++i) {
        if (svcQueryMemory(&info, &pageinfo, addr) != 0) {
            break;
        }
        if (info.type == 0 && info.size >= 0x1000ULL) {
            uint64_t candidate = (info.addr + 0xFFFULL) & ~0xFFFULL;
            if (svcMapProcessMemory(candidate, proc_handle, src_page, 0x1000ULL) == 0) {
                return candidate;
            }
        }
        uint64_t next = info.addr + info.size;
        if (next <= addr) {
            break;
        }
        addr = next;
    }
    return 0;
}

static void WriteStubAndTrampoline(
    uint32_t* pool_rw,
    uintptr_t pool_rx,
    size_t    slot_words,
    uintptr_t site_addr,
    uint32_t  orig_word,
    uintptr_t callback_addr
) {
    uintptr_t stub_addr  = pool_rx + slot_words * 4;
    uintptr_t tramp_addr = pool_rx + (slot_words + 6) * 4;

    uint32_t* stub_rw  = pool_rw + slot_words;
    uint32_t* tramp_rw = pool_rw + slot_words + 6;

    stub_rw[0] = 0xF81F03FEu; // stur x30, [sp, #-0x10]
    stub_rw[1] = EncodeBranch(stub_addr + 4, reinterpret_cast<uintptr_t>(&exl_inline_float_hook_impl[0]), true);
    stub_rw[2] = 0xF85F03FEu; // ldur x30, [sp, #-0x10]
    stub_rw[3] = EncodeBranch(stub_addr + 12, tramp_addr, false);
    stub_rw[4] = static_cast<uint32_t>(callback_addr & 0xFFFFFFFFULL);
    stub_rw[5] = static_cast<uint32_t>(callback_addr >> 32);

    tramp_rw[0] = orig_word;
    int64_t back_delta = static_cast<int64_t>((site_addr + 4) - (tramp_addr + 4));
    if (back_delta >= -(1LL << 27) && back_delta < (1LL << 27)) {
        tramp_rw[1] = EncodeBranch(tramp_addr + 4, site_addr + 4, false);
    } else {
        tramp_rw[1] = 0xD503201Fu; // nop
        tramp_rw[2] = 0x58000051u; // ldr x17, #8
        tramp_rw[3] = 0xD61F0220u; // br x17
        uint64_t back = site_addr + 4;
        tramp_rw[4] = static_cast<uint32_t>(back & 0xFFFFFFFFULL);
        tramp_rw[5] = static_cast<uint32_t>(back >> 32);
    }
}

static void PatchSite(uint32_t proc_handle, uintptr_t site_addr, uintptr_t stub_addr) {
    uint64_t site_page = site_addr & ~0xFFFULL;
    uint64_t site_rw   = FindFreeAliasPage(proc_handle, site_page);
    if (!site_rw) {
        return;
    }
    uint32_t* patch_rw = reinterpret_cast<uint32_t*>(site_rw + (site_addr - site_page));
    *patch_rw = EncodeBranch(site_addr, stub_addr, false);
    svcUnmapProcessMemory(site_rw, proc_handle, site_page, 0x1000ULL);
}

extern "C" void stamina_warning_init() {
    uintptr_t main_base = FindMainBase();
    if (!main_base) {
        return;
    }
    g_main_base = main_base;

    uint64_t proc_handle_u64 = 0;
    if (svcGetInfo(&proc_handle_u64, 65001, 0, 0) != 0) {
        return;
    }
    uint32_t proc_handle = static_cast<uint32_t>(proc_handle_u64);

    uintptr_t pool_rx   = reinterpret_cast<uintptr_t>(&g_hook_pool[0]);
    uint64_t  pool_page = pool_rx & ~0xFFFULL;
    uint64_t  pool_rw_u = FindFreeAliasPage(proc_handle, pool_page);
    if (!pool_rw_u) {
        return;
    }
    uint32_t* pool_rw = reinterpret_cast<uint32_t*>(pool_rw_u + (pool_rx - pool_page));

    // Hook 0: Stamina check every frame at main+0x4ccbc0
    uintptr_t site0 = main_base + kHookSiteOffset;
    WriteStubAndTrampoline(pool_rw, pool_rx, 0, site0, kExpectedOriginalWord,
                           reinterpret_cast<uintptr_t>(&StaminaWarningCallback));

    // Hook 1: Capture Pa_StaminaGauge_00* root pane at main+0xba78a8
    bool install_gauge_hook = (*reinterpret_cast<const uint32_t*>(main_base + kGaugeHookSiteOffset) == kExpectedGaugeWord);
    uintptr_t site1 = main_base + kGaugeHookSiteOffset;
    if (install_gauge_hook) {
        WriteStubAndTrampoline(pool_rw, pool_rx, 16, site1, kExpectedGaugeWord,
                               reinterpret_cast<uintptr_t>(&CaptureStaminaGaugeCallback));
    }

    // Hook 2: Patch P_GaugeMain_00..02 Material Black+White colors to yellow in Layout::CalculateMtx (after Animate, before GPU upload)
    bool install_calc_mtx = (*reinterpret_cast<const uint32_t*>(main_base + kCalcMtxHookOffset) == kExpectedCalcMtxWord);
    uintptr_t site2 = main_base + kCalcMtxHookOffset;
    if (install_calc_mtx) {
        WriteStubAndTrampoline(pool_rw, pool_rx, 32, site2, kExpectedCalcMtxWord,
                               reinterpret_cast<uintptr_t>(&ApplyMaterialTintCallback));
    }

    svcUnmapProcessMemory(pool_rw_u, proc_handle, pool_page, 0x1000ULL);

    PatchSite(proc_handle, site0, pool_rx + 0 * 4);
    if (install_gauge_hook) {
        PatchSite(proc_handle, site1, pool_rx + 16 * 4);
    }
    if (install_calc_mtx) {
        PatchSite(proc_handle, site2, pool_rx + 32 * 4);
    }
}

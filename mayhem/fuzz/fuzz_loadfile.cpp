// Fuzzes opening an untrusted binary in Cutter: CutterCore::loadFile (rizin bin loader with
// RzBin info, as test/common/TestEnv.cpp openFile does), analysis of the entry function, and
// the CutterCore list getters that walk the loaded file into Cutter's model descriptions
// (functions, imports, exports, symbols, headers, relocs, sections, segments, entrypoints,
// classes, strings, flags).
//
// One CutterCore is booted once (offscreen QApplication, isolated settings, no plugins), like
// test/common/TestEnv.cpp runCoreTest. Right after boot the whole rizin config (asm.arch,
// asm.bits, cfg.bigendian, bin.baddr, io.va, ...) is snapshotted, with bin.dbginfo turned off
// first (DWARF types would otherwise persist in the type DB across inputs). After every input the harness
// closes all files, removes analysed functions, xrefs, comments/metadata, hints and flags, clears
// the seek undo/redo history and puts every config key the input changed back to its snapshot
// value, so each input is analysed by the same core whatever came before it.
#include "FuzzEnv.h"
#include "core/Cutter.h"
#include "core/CutterDescriptions.h"

#include <QTemporaryFile>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

using ConfigSnapshot = std::vector<std::pair<std::string, std::string>>;

static ConfigSnapshot &configSnapshot()
{
    static ConfigSnapshot snapshot;
    return snapshot;
}

struct SnapshotCtx
{
    RzConfig *cfg;
    ConfigSnapshot *out;
};

static bool snapshotEntry(const RzConfigEntry *entry, void *user)
{
    auto *ctx = static_cast<SnapshotCtx *>(user);
    const char *name = rz_config_entry_get_name(entry);
    if (!name || !*name || rz_config_is_readonly(ctx->cfg, name)) {
        return true;
    }
    char *value = rz_config_get_as_string(ctx->cfg, name);
    ctx->out->emplace_back(name, value ? value : "");
    free(value);
    return true;
}

static void takeConfigSnapshot(CutterCore *cutter)
{
    RzCoreLocked core(cutter);
    SnapshotCtx ctx { core->config, &configSnapshot() };
    rz_config_iterate_over(core->config, snapshotEntry, &ctx);
}

// Sets every key that differs from the boot snapshot back to it. Setting one key can run a
// callback that changes another (asm.arch -> asm.bits), so repeat until nothing differs.
static void restoreConfigSnapshot(CutterCore *cutter)
{
    RzCoreLocked core(cutter);
    for (int pass = 0; pass < 4; pass++) {
        bool changed = false;
        for (const auto &kv : configSnapshot()) {
            char *now = rz_config_get_as_string(core->config, kv.first.c_str());
            bool same = now && kv.second == now;
            free(now);
            if (!same) {
                rz_config_set_any(core->config, kv.first.c_str(), kv.second.c_str());
                changed = true;
            }
        }
        if (!changed) {
            break;
        }
    }
}

static void initCutterResources()
{
    Q_INIT_RESOURCE(resources);
}

static CutterCore *fuzzCore()
{
    static CutterCore *core = nullptr;
    if (!core) {
        cutterFuzzInit();
        initCutterResources();
        qRegisterMetaType<QList<StringDescription>>();
        qRegisterMetaType<QList<FunctionDescription>>();
        core = new CutterCore();
        core->initialize(false);
        core->setSettings();
        // DWARF/PDB ingestion (rizin's RzBin debug-info parser) is out of scope for this target:
        // it stores parsed types in analysis->typedb and fills the analysis debug-info maps, and
        // neither `o--` nor the config restore clears them (rz_analysis_purge would, but it also
        // wipes the type DB initialize() loads). With bin.dbginfo off no input can leave types
        // behind that change how a later input is analysed. Set before the snapshot so the
        // restore keeps it off.
        core->setConfig("bin.dbginfo", false);
        takeConfigSnapshot(core);
    }
    return core;
}

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    fuzzCore();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    CutterCore *core = fuzzCore();
    QTemporaryFile file; // created in QDir::tempPath() ($TMPDIR), removed on scope exit
    if (!file.open()) {
        return 0;
    }
    file.write(reinterpret_cast<const char *>(data), static_cast<qint64>(size));
    file.flush();

    if (core->loadFile(file.fileName(), 0, 0, RZ_PERM_R, 1, true)) {
        core->cmdRaw("af");
        core->getAllFunctions();
        core->getAllImports();
        core->getAllExports();
        core->getAllSymbols();
        core->getAllHeaders();
        core->getAllRelocs();
        core->getAllSections();
        core->getAllSegments();
        core->getAllEntrypoint();
        core->getAllClassesFromBin();
        core->getAllStrings(false);
        core->getAllFlags();
    }
    core->cmdRaw("o--");
    core->cmdRaw("ax-*");
    core->cmdRaw("C-*");
    core->cmdRaw("ah-*");
    core->cmdRaw("af-*");
    core->cmdRaw("f-*");
    {
        RzCoreLocked locked(core);
        rz_core_seek_reset(locked);
    }
    restoreConfigSnapshot(core);
    return 0;
}

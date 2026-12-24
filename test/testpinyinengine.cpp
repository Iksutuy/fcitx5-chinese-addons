/*
 * SPDX-FileCopyrightText: 2026 fcitx5-android-bibi-keyboard contributors
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "testdir.h"
#include "testfrontend_public.h"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>
#include <vector>
#include <fcitx-config/rawconfig.h>
#include <fcitx-utils/event.h>
#include <fcitx-utils/key.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/standardpaths.h>
#include <fcitx/addoninstance.h>
#include <fcitx/addonmanager.h>
#include <fcitx/candidatelist.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputmethodgroup.h>
#include <fcitx/inputmethodmanager.h>
#include <fcitx/inputpanel.h>
#include <fcitx/instance.h>

using namespace fcitx;

namespace {

namespace pathfs = std::filesystem;

std::unique_ptr<EventSourceTime> endTestEvent;

std::string joinPaths(const std::vector<std::string> &paths) {
    std::string result;
    for (const auto &path : paths) {
        if (path.empty()) {
            continue;
        }
        if (!result.empty()) {
            result.push_back(':');
        }
        result += path;
    }
    return result;
}

void writeFile(const pathfs::path &path, const std::string &content) {
    pathfs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << content;
}

std::string readFile(const pathfs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in),
                       std::istreambuf_iterator<char>());
}

bool fileContains(const pathfs::path &path, std::string_view needle) {
    return readFile(path).find(needle) != std::string::npos;
}

int findCandidate(InputContext *ic, std::string_view word) {
    auto candList = ic->inputPanel().candidateList();
    if (!candList) {
        return -1;
    }
    for (int i = 0; i < candList->toBulk()->totalSize(); i++) {
        const auto &candidate = candList->toBulk()->candidateFromAll(i);
        if (candidate.text().toString() == word) {
            return i;
        }
    }
    return -1;
}

int findCandidateOrDie(InputContext *ic, std::string_view word) {
    auto index = findCandidate(ic, word);
    FCITX_ASSERT(index >= 0) << "Failed to find candidate " << word;
    return index;
}

void findAndSelectCandidate(InputContext *ic, std::string_view word) {
    auto candList = ic->inputPanel().candidateList();
    FCITX_ASSERT(candList);
    candList->candidate(findCandidateOrDie(ic, word)).select(ic);
}

void typeInput(AddonInstance *testfrontend, const ICUUID &uuid,
               std::string_view input) {
    for (const char ch : input) {
        testfrontend->call<ITestFrontend::keyEvent>(
            uuid, Key(std::string(1, ch)), false);
    }
}

void setPinyinMemoryConfig(AddonInstance *pinyin, bool learning,
                           bool selection, bool alias) {
    RawConfig config;
    config.setValueByPath("Learning", learning ? "True" : "False");
    config.setValueByPath("SelectionMemory", selection ? "True" : "False");
    config.setValueByPath("TypoAliasMemory", alias ? "True" : "False");
    pinyin->setConfig(config);
}

constexpr const char *kSelectionHeader =
    "# libime-pinyin-selection-memory v1\n";
constexpr const char *kAliasHeader =
    "# libime-pinyin-typo-alias-memory v1\n";

} // namespace

int main() {
    const pathfs::path base =
        pathfs::temp_directory_path() /
        ("fcitx5-addon-memory-test-" +
         std::to_string(static_cast<long long>(getpid())));
    pathfs::remove_all(base);
    const pathfs::path dataHome = base / "data";
    const pathfs::path configHome = base / "config";
    const pathfs::path selectionFile = dataHome / "pinyin" / "user.selection";
    const pathfs::path aliasFile = dataHome / "pinyin" / "user.typo_alias";
    pathfs::create_directories(dataHome / "pinyin");
    pathfs::create_directories(configHome);

    const auto epochNow =
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count();
    writeFile(selectionFile,
              std::string(kSelectionHeader) +
                  "# text\tpinyin\tcount\tlast_seen\n" + "开法\tkai'fa\t2\t" +
                  std::to_string(epochNow) + "\n");
    writeFile(aliasFile,
              std::string(kAliasHeader) +
                  "# raw\tword\tpinyin\tcount\tlast_seen\n" +
                  "aishangnni\t爱上你\tai'shang'ni\t2\t" +
                  std::to_string(epochNow) + "\n" + "kaifaa\t开法\tkai'fa\t2\t" +
                  std::to_string(epochNow) + "\n");

    setenv("FCITX_DATA_HOME", dataHome.c_str(), 1);
    setenv("FCITX_CONFIG_HOME", configHome.c_str(), 1);
    setenv("XDG_DATA_HOME", dataHome.c_str(), 1);
    setenv("XDG_CONFIG_HOME", configHome.c_str(), 1);
    unsetenv("SKIP_FCITX_USER_PATH");

    std::vector<std::string> addonDirs{
        TESTING_BINARY_DIR "/bin",
        StandardPaths::fcitxPath("addondir").string()};
    setenv("FCITX_ADDON_DIRS", joinPaths(addonDirs).c_str(), 1);
    std::vector<std::string> dataDirs{
        TESTING_BINARY_DIR "/test",
        TESTING_BINARY_DIR "/im",
        TESTING_BINARY_DIR "/modules",
        TESTING_SOURCE_DIR "/modules",
        StandardPaths::fcitxPath("pkgdatadir").string(),
        StandardPaths::fcitxPath("pkgdatadir", "testing").string()};
    setenv("FCITX_DATA_DIRS", joinPaths(dataDirs).c_str(), 1);

    char arg0[] = "testpinyinengine";
    char arg1[] = "--disable=all";
    char arg2[] = "--enable=testim,testfrontend,pinyin,punctuation,"
                  "pinyinhelper,spell,quickphrase";
    char *argv[] = {arg0, arg1, arg2};
    Log::setLogRule("default=5,pinyin=5,*=5");
    Instance instance(FCITX_ARRAY_SIZE(argv), argv);
    instance.addonManager().registerDefaultLoader(nullptr);

    instance.eventDispatcher().schedule([&instance]() {
        auto *pinyin = instance.addonManager().addon("pinyin", true);
        FCITX_ASSERT(pinyin);
        auto group = instance.inputMethodManager().currentGroup();
        group.inputMethodList().clear();
        group.inputMethodList().push_back(
            InputMethodGroupItem("keyboard-us"));
        group.inputMethodList().push_back(InputMethodGroupItem("pinyin"));
        group.setDefaultInputMethod("");
        instance.inputMethodManager().setGroup(std::move(group));
    });

    instance.eventDispatcher().schedule([&instance, selectionFile, aliasFile]() {
        auto *pinyin = instance.addonManager().addon("pinyin");
        auto *testfrontend = instance.addonManager().addon("testfrontend");
        FCITX_ASSERT(pinyin);
        FCITX_ASSERT(testfrontend);
        auto uuid =
            testfrontend->call<ITestFrontend::createInputContext>("testapp");
        auto *ic = instance.inputContextManager().findByUUID(uuid);
        FCITX_ASSERT(ic);
        instance.setCurrentInputMethod(ic, "pinyin", true);

        // Default disabled: saving must not touch existing learning files.
        FCITX_ASSERT(fileContains(selectionFile, "开法"));
        FCITX_ASSERT(fileContains(aliasFile, "aishangnni"));
        pinyin->save();
        FCITX_ASSERT(fileContains(selectionFile, "开法"));
        FCITX_ASSERT(fileContains(aliasFile, "aishangnni"));

        // Enabling lazily loads the files and boosts existing candidates.
        setPinyinMemoryConfig(pinyin, true, true, true);
        typeInput(testfrontend, uuid, "kaifa");
        FCITX_ASSERT(findCandidateOrDie(ic, "开法") == 1)
            << "lazy-loaded selection memory should boost 开法";
        ic->reset();

        // Learning is the master switch: disabling it disables memory too,
        // without discarding the loaded entries.
        setPinyinMemoryConfig(pinyin, false, true, true);
        typeInput(testfrontend, uuid, "kaifa");
        FCITX_ASSERT(findCandidateOrDie(ic, "开法") == 2)
            << "Learning=false must disable memory boost";
        ic->reset();

        setPinyinMemoryConfig(pinyin, true, true, true);
        typeInput(testfrontend, uuid, "kaifa");
        FCITX_ASSERT(findCandidateOrDie(ic, "开法") == 1);
        ic->reset();

        // Save persists both loaded memories.
        pinyin->save();
        FCITX_ASSERT(fileContains(selectionFile, "开法"));
        FCITX_ASSERT(fileContains(aliasFile, "aishangnni"));
        FCITX_ASSERT(fileContains(aliasFile, "kaifaa"));

        // Disabling memory (or Learning) before save must not overwrite the
        // existing learning files with in-memory state.
        const std::string sentinelSelection =
            std::string(kSelectionHeader) + "# sentinel\n";
        const std::string sentinelAlias =
            std::string(kAliasHeader) + "# sentinel\n";
        writeFile(selectionFile, sentinelSelection);
        writeFile(aliasFile, sentinelAlias);
        setPinyinMemoryConfig(pinyin, true, false, false);
        pinyin->save();
        FCITX_ASSERT(readFile(selectionFile) == sentinelSelection);
        FCITX_ASSERT(readFile(aliasFile) == sentinelAlias);
        setPinyinMemoryConfig(pinyin, true, true, true);
        pinyin->save();
        FCITX_ASSERT(fileContains(selectionFile, "开法"));
        FCITX_ASSERT(fileContains(aliasFile, "aishangnni"));

        // forgetCandidate removes the selection memory entry and alias target.
        typeInput(testfrontend, uuid, "kaifa");
        testfrontend->call<ITestFrontend::keyEvent>(
            uuid, Key("Control+7"), false);
        FCITX_ASSERT(findCandidate(ic, "开法") >= 0);
        findAndSelectCandidate(ic, "开法");
        ic->reset();
        pinyin->save();
        FCITX_ASSERT(!fileContains(selectionFile, "开法"));
        FCITX_ASSERT(!fileContains(aliasFile, "kaifaa"));
        FCITX_ASSERT(fileContains(aliasFile, "aishangnni"));

        // Explicit clears persist immediately (without save()).
        pinyin->setSubConfig("clearselection", RawConfig{});
        FCITX_ASSERT(!fileContains(selectionFile, "开法"));
        FCITX_ASSERT(readFile(selectionFile).starts_with(kSelectionHeader));
        pinyin->setSubConfig("cleartypoalias", RawConfig{});
        FCITX_ASSERT(!fileContains(aliasFile, "aishangnni"));
        FCITX_ASSERT(readFile(aliasFile).starts_with(kAliasHeader));

        // clearalldict clears all four learning files immediately.
        writeFile(selectionFile,
                  std::string(kSelectionHeader) + "开法\tkai'fa\t2\t0\n");
        writeFile(aliasFile, std::string(kAliasHeader) +
                                 "aishangnni\t爱上你\tai'shang'ni\t2\t0\n");
        pinyin->setSubConfig("clearalldict", RawConfig{});
        FCITX_ASSERT(pathfs::exists(selectionFile));
        FCITX_ASSERT(pathfs::exists(aliasFile));
        FCITX_ASSERT(pathfs::exists(selectionFile.parent_path() / "user.dict"));
        FCITX_ASSERT(pathfs::exists(selectionFile.parent_path() / "user.history"));
        FCITX_ASSERT(!fileContains(selectionFile, "开法"));
        FCITX_ASSERT(!fileContains(aliasFile, "aishangnni"));

        endTestEvent = instance.eventLoop().addTimeEvent(
            CLOCK_MONOTONIC, now(CLOCK_MONOTONIC) + 2000000, 0,
            [&instance](EventSourceTime *, uint64_t) {
                instance.exit();
                return true;
            });
    });

    instance.exec();
    endTestEvent.reset();
    pathfs::remove_all(base);
    return 0;
}

/*
 * SPDX-FileCopyrightText: 2026 fcitx5-android-bibi-keyboard contributors
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <fcitx-utils/log.h>
#include <fcitx-utils/standardpaths.h>
#include <libime/pinyin/userselectionmemory.h>
#include <libime/pinyin/usertypoaliasmemory.h>
#include "pinyinmemory.h"

namespace {

namespace fs = std::filesystem;

struct TempDir {
    TempDir() {
        path = fs::temp_directory_path() /
               ("fcitx5-pinyin-memory-test-" +
                std::to_string(static_cast<long long>(getpid())));
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    fs::path path;
};

bool closeTo(float actual, float expected) {
    return std::fabs(actual - expected) < 1e-4F;
}

void writeFile(const fs::path &path, const std::string &content) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << content;
}

void testSelectionMemoryFile(const TempDir &temp) {
    const fs::path dataHome = temp.path / "data";
    fs::create_directories(dataHome);
    setenv("FCITX_DATA_HOME", dataHome.c_str(), 1);
    setenv("XDG_DATA_HOME", dataHome.c_str(), 1);
    unsetenv("SKIP_FCITX_USER_PATH");
    unsetenv("FCITX_DATA_HOME_DUMMY");
    fcitx::StandardPaths paths("fcitx5", {}, {});

    // Missing file is an empty memory, not an error.
    libime::UserSelectionMemory memory;
    memory.setEnabled(true);
    std::string error = "unused";
    FCITX_ASSERT(fcitx::loadPinyinSelectionMemory(paths, memory, &error));
    FCITX_ASSERT(memory.empty());

    // Roundtrip with escaping and count threshold.
    memory.record("tab\ttext", "ta'b");
    memory.record("tab\ttext", "ta'b");
    memory.record("普通词", "pu'tong'ci");
    memory.record("普通词", "pu'tong'ci");
    FCITX_ASSERT(fcitx::savePinyinSelectionMemory(paths, memory));
    const fs::path file = dataHome / "pinyin" / "user.selection";
    FCITX_ASSERT(fs::exists(file)) << file;
    {
        std::ifstream in(file, std::ios::binary);
        std::string firstLine;
        std::getline(in, firstLine);
        FCITX_ASSERT(firstLine == "# libime-pinyin-selection-memory v1")
            << firstLine;
    }
    libime::UserSelectionMemory loaded;
    loaded.setEnabled(true);
    error.clear();
    FCITX_ASSERT(fcitx::loadPinyinSelectionMemory(paths, loaded, &error))
        << error;
    FCITX_ASSERT(loaded.size() == 2);
    FCITX_ASSERT(closeTo(loaded.boost("tab\ttext", "ta'b"), 0.5F));
    FCITX_ASSERT(closeTo(loaded.boost("普通词", "pu'tong'ci"), 0.5F));

    // Corrupt file: load fails, reports error and preserves existing entries.
    writeFile(file, "not a memory file\n");
    error.clear();
    FCITX_ASSERT(!fcitx::loadPinyinSelectionMemory(paths, loaded, &error));
    FCITX_ASSERT(!error.empty());
    FCITX_ASSERT(loaded.size() == 2);
    FCITX_ASSERT(closeTo(loaded.boost("tab\ttext", "ta'b"), 0.5F));

    // Saving an empty memory writes a valid header-only file.
    libime::UserSelectionMemory empty;
    FCITX_ASSERT(fcitx::savePinyinSelectionMemory(paths, empty));
    libime::UserSelectionMemory reloaded;
    FCITX_ASSERT(fcitx::loadPinyinSelectionMemory(paths, reloaded));
    FCITX_ASSERT(reloaded.empty());
}

void testTypoAliasMemoryFile(const TempDir &temp) {
    const fs::path dataHome = temp.path / "data-alias";
    fs::create_directories(dataHome);
    setenv("FCITX_DATA_HOME", dataHome.c_str(), 1);
    setenv("XDG_DATA_HOME", dataHome.c_str(), 1);
    unsetenv("SKIP_FCITX_USER_PATH");
    fcitx::StandardPaths paths("fcitx5", {}, {});

    libime::UserTypoAliasMemory memory;
    memory.setEnabled(true);
    std::string error = "unused";
    FCITX_ASSERT(fcitx::loadPinyinTypoAliasMemory(paths, memory, &error));
    FCITX_ASSERT(memory.empty());

    memory.record("aishangnni", "爱上你", "ai'shang'ni");
    memory.record("aishangnni", "爱上你", "ai'shang'ni");
    memory.record("raw\twith\ttabs", "词\t语", "ci'yu");
    memory.record("raw\twith\ttabs", "词\t语", "ci'yu");
    FCITX_ASSERT(fcitx::savePinyinTypoAliasMemory(paths, memory));
    const fs::path file = dataHome / "pinyin" / "user.typo_alias";
    FCITX_ASSERT(fs::exists(file)) << file;
    {
        std::ifstream in(file, std::ios::binary);
        std::string firstLine;
        std::getline(in, firstLine);
        FCITX_ASSERT(firstLine == "# libime-pinyin-typo-alias-memory v1")
            << firstLine;
    }
    libime::UserTypoAliasMemory loaded;
    loaded.setEnabled(true);
    error.clear();
    FCITX_ASSERT(fcitx::loadPinyinTypoAliasMemory(paths, loaded, &error))
        << error;
    FCITX_ASSERT(loaded.size() == 2);
    FCITX_ASSERT(closeTo(
        loaded.boost("aishangnni", "爱上你", "ai'shang'ni"), 0.5F));
    FCITX_ASSERT(closeTo(loaded.boost("raw\twith\ttabs", "词\t语", "ci'yu"),
                         0.5F));

    writeFile(file, "# libime-pinyin-typo-alias-memory v1\nbroken\n");
    error.clear();
    FCITX_ASSERT(!fcitx::loadPinyinTypoAliasMemory(paths, loaded, &error));
    FCITX_ASSERT(!error.empty());
    FCITX_ASSERT(loaded.size() == 2);
    FCITX_ASSERT(closeTo(
        loaded.boost("aishangnni", "爱上你", "ai'shang'ni"), 0.5F));
}

void testSaveFailure(const TempDir &temp) {
    // A regular file at the pinyin directory path makes creating the memory
    // file fail, even when the test runs as root.
    const fs::path dataHome = temp.path / "data-blocked";
    fs::create_directories(dataHome);
    writeFile(dataHome / "pinyin", "not a directory");
    setenv("FCITX_DATA_HOME", dataHome.c_str(), 1);
    setenv("XDG_DATA_HOME", dataHome.c_str(), 1);
    unsetenv("SKIP_FCITX_USER_PATH");
    fcitx::StandardPaths paths("fcitx5", {}, {});

    libime::UserSelectionMemory selection;
    selection.record("词", "ci");
    FCITX_ASSERT(!fcitx::savePinyinSelectionMemory(paths, selection));
    libime::UserTypoAliasMemory alias;
    alias.record("raw", "词", "ci");
    FCITX_ASSERT(!fcitx::savePinyinTypoAliasMemory(paths, alias));

    // An inaccessible path cannot be read; a missing file is treated as an
    // empty memory and clears stale in-memory entries.
    libime::UserSelectionMemory loaded;
    loaded.record("keep", "py");
    loaded.record("keep", "py");
    std::string error;
    FCITX_ASSERT(fcitx::loadPinyinSelectionMemory(paths, loaded, &error));
    FCITX_ASSERT(loaded.empty());
}

void testExistingUnreadableFile(const TempDir &temp) {
    // A directory at the memory file path exists, so it must not be treated as
    // a missing file: load fails and keeps existing entries.
    const fs::path dataHome = temp.path / "data-invalid";
    fs::create_directories(dataHome / "pinyin" / "user.selection");
    setenv("FCITX_DATA_HOME", dataHome.c_str(), 1);
    setenv("XDG_DATA_HOME", dataHome.c_str(), 1);
    unsetenv("SKIP_FCITX_USER_PATH");
    fcitx::StandardPaths paths("fcitx5", {}, {});

    libime::UserSelectionMemory loaded;
    loaded.record("keep", "py");
    loaded.record("keep", "py");
    std::string error;
    FCITX_ASSERT(!fcitx::loadPinyinSelectionMemory(paths, loaded, &error));
    FCITX_ASSERT(!error.empty());
    FCITX_ASSERT(loaded.size() == 1);
    FCITX_ASSERT(loaded.find("keep", "py"));
}

} // namespace

int main() {
    TempDir temp;
    testSelectionMemoryFile(temp);
    testTypoAliasMemoryFile(temp);
    testSaveFailure(temp);
    testExistingUnreadableFile(temp);
    return 0;
}

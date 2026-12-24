/*
 * SPDX-FileCopyrightText: 2026 fcitx5-android-bibi-keyboard contributors
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "pinyinmemory.h"
#include <exception>
#include <fcitx-utils/fdstreambuf.h>
#include <istream>
#include <ostream>
#include <string>
#include <fcitx-utils/standardpaths.h>
#include <libime/pinyin/userselectionmemory.h>
#include <libime/pinyin/usertypoaliasmemory.h>

namespace fcitx {

namespace {

template <typename Memory>
bool loadMemory(const StandardPaths &paths, const char *path, Memory &memory,
                std::string *error) {
    // Distinguish a missing file from an existing but unreadable one: only a
    // missing file clears existing in-memory entries and succeeds.
    if (paths.locate(StandardPathsType::PkgData, path,
                     StandardPathsMode::User).empty()) {
        memory.clear();
        return true;
    }
    auto file = paths.open(StandardPathsType::PkgData, path,
                           StandardPathsMode::User);
    if (!file.isValid()) {
        if (error) {
            *error = "open error";
        }
        return false;
    }
    try {
        IFDStreamBuf buffer(file.fd());
        std::istream in(&buffer);
        memory.load(in);
        if (in.bad()) {
            if (error) {
                *error = "read error";
            }
            return false;
        }
    } catch (const std::exception &e) {
        if (error) {
            *error = e.what();
        }
        return false;
    }
    return true;
}

template <typename Memory>
bool saveMemory(const StandardPaths &paths, const char *path,
                const Memory &memory) {
    return paths.safeSave(StandardPathsType::PkgData, path,
                          [&memory](int fd) {
                              OFDStreamBuf buffer(fd);
                              std::ostream out(&buffer);
                              try {
                                  memory.save(out);
                                  return static_cast<bool>(out);
                              } catch (const std::exception &) {
                                  return false;
                              }
                          });
}

} // namespace

bool loadPinyinSelectionMemory(const StandardPaths &paths,
                               libime::UserSelectionMemory &memory,
                               std::string *error) {
    return loadMemory(paths, PinyinSelectionMemoryPath, memory, error);
}

bool savePinyinSelectionMemory(const StandardPaths &paths,
                               const libime::UserSelectionMemory &memory) {
    return saveMemory(paths, PinyinSelectionMemoryPath, memory);
}

bool loadPinyinTypoAliasMemory(const StandardPaths &paths,
                               libime::UserTypoAliasMemory &memory,
                               std::string *error) {
    return loadMemory(paths, PinyinTypoAliasMemoryPath, memory, error);
}

bool savePinyinTypoAliasMemory(const StandardPaths &paths,
                               const libime::UserTypoAliasMemory &memory) {
    return saveMemory(paths, PinyinTypoAliasMemoryPath, memory);
}

} // namespace fcitx

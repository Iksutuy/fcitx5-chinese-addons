/*
 * SPDX-FileCopyrightText: 2026 fcitx5-android-bibi-keyboard contributors
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#ifndef _FCITX5_CHINESE_ADDONS_PINYIN_MEMORY_H_
#define _FCITX5_CHINESE_ADDONS_PINYIN_MEMORY_H_

#include <string>
#include <fcitx-utils/standardpaths.h>
#include <libime/pinyin/userselectionmemory.h>
#include <libime/pinyin/usertypoaliasmemory.h>

namespace fcitx {

constexpr const char *PinyinSelectionMemoryPath = "pinyin/user.selection";
constexpr const char *PinyinTypoAliasMemoryPath = "pinyin/user.typo_alias";

/**
 * Load selection memory from PkgData/pinyin/user.selection (user path).
 *
 * A missing file clears the in-memory storage and succeeds. A malformed or
 * unreadable file returns false, reports an error and leaves the existing
 * in-memory entries untouched.
 */
bool loadPinyinSelectionMemory(const StandardPaths &paths,
                               libime::UserSelectionMemory &memory,
                               std::string *error = nullptr);

/// Atomically save selection memory to PkgData/pinyin/user.selection.
bool savePinyinSelectionMemory(const StandardPaths &paths,
                               const libime::UserSelectionMemory &memory);

/**
 * Load typo alias memory from PkgData/pinyin/user.typo_alias (user path).
 *
 * Semantics match loadPinyinSelectionMemory.
 */
bool loadPinyinTypoAliasMemory(const StandardPaths &paths,
                               libime::UserTypoAliasMemory &memory,
                               std::string *error = nullptr);

/// Atomically save typo alias memory to PkgData/pinyin/user.typo_alias.
bool savePinyinTypoAliasMemory(const StandardPaths &paths,
                               const libime::UserTypoAliasMemory &memory);

} // namespace fcitx

#endif // _FCITX5_CHINESE_ADDONS_PINYIN_MEMORY_H_

// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#ifndef I18N_H
#define I18N_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Language index for the I18n system
 *
 * The order must match the columns of the pointer tables in the string modules.
 */
typedef enum
{
    LANG_DE = 0,
    LANG_EN = 1,
    LANG_COUNT
} LangIndex;

/**
 * @brief Identifiers of the string modules
 *
 * Each key holds the identifier of its module in the upper byte and the position in that module's pointer table in the lower byte. A single `STR(key)` therefore covers all modules in C, although each module has its own enum and its own table.
 */
typedef enum
{
    I18N_MODULE_COMMON = 0, ///< Strings_common.h
    I18N_MODULE_RADIO,      ///< Strings_radio.h
    I18N_MODULE_MENU,       ///< Strings_menu.h
    I18N_MODULE_SETUP,      ///< Strings_setup.h
    I18N_MODULE_WEB,        ///< Strings_web.h
    I18N_MODULE_COUNT
} I18nModule;

#define I18N_KEY_BASE(module) ((unsigned)(module) << 8)            ///< first key of a module
#define I18N_KEY_MODULE(key)  ((I18nModule)((unsigned)(key) >> 8)) ///< module of a key
#define I18N_KEY_INDEX(key)   ((size_t)((unsigned)(key) & 0xFFu))  ///< position in the pointer table

#include "Strings_common.h"
#include "Strings_menu.h"
#include "Strings_radio.h"
#include "Strings_setup.h"
#include "Strings_web.h"

/**
 * @brief Returns the current language as an index
 * @return LANG_DE or LANG_EN
 */
LangIndex I18n_currentLang(void);

/**
 * @brief Returns the current language as a code
 * @return "de" or "en"
 */
const char *I18n_languageCode(void);

/**
 * @brief Sets the language
 * @param code Code "de" or "en", anything else falls back to German
 *
 * If the language changes, `I18n_onLanguageChanged()` is called. Storing it permanently is up to the caller.
 */
void I18n_setLanguage(const char *code);

/**
 * @brief Returns the translated text in the current language
 * @param key Key from one of the string modules
 * @return Never NULL, an empty string if all else fails
 */
const char *I18n_str(unsigned key);

/**
 * @brief Returns the text in a particular language
 * @param key Key from one of the string modules
 * @param lang Requested language
 * @return Never NULL, an empty string if all else fails
 *
 * Used by the test tools, which look at both languages side by side.
 */
const char *I18n_strLang(unsigned key, LangIndex lang);

/**
 * @brief Formats a translated text with placeholders
 * @param dst Destination buffer
 * @param dstSize Size of the destination buffer in bytes
 * @param key Key whose text contains printf placeholders
 * @return Number of characters written, without the null terminator
 */
size_t I18n_format(char *dst, size_t dstSize, unsigned key, ...);

/**
 * @brief Returns the number of keys in a module
 * @param module Identifier of the module
 * @return Number of entries in its pointer table
 */
size_t I18n_keyCount(I18nModule module);

/**
 * @brief Signals that the language has been changed
 */
void I18n_onLanguageChanged(void);

/**
 * @brief Checks and clears the flag for a language change
 * @return true if the language has been changed since the last call
 *
 * The display then redraws everything.
 */
bool I18n_consumeLanguageChanged(void);

// ============================================================================
// SHORT FORM MACROS
// ============================================================================

#define STR(key)            I18n_str(key)
#define STRF(buf, key, ...) I18n_format((buf), sizeof(buf), (key), ##__VA_ARGS__)

#endif // I18N_H

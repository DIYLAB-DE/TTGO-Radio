// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include "I18n.h"

#include <stdarg.h>
#include <stdio.h>

// ===================================================================
// External lookup functions from the string modules
// ===================================================================

extern const char *i18n_getCommon(CommonKey key, LangIndex lang);
extern const char *i18n_getRadio(RadioKey key, LangIndex lang);
extern const char *i18n_getMenu(MenuKey key, LangIndex lang);
extern const char *i18n_getSetup(SetupKey key, LangIndex lang);
extern const char *i18n_getWeb(WebKey key, LangIndex lang);

// ===================================================================
// Language index
// ===================================================================

static volatile LangIndex s_lang = LANG_EN; ///< current language
static volatile bool s_dirty = false;       ///< language has been changed, the display must redraw

/**
 * @brief Returns the current language as an index
 */
LangIndex I18n_currentLang(void)
{
    return s_lang;
}

/**
 * @brief Returns the current language as a code
 */
const char *I18n_languageCode(void)
{
    return s_lang == LANG_EN ? "en" : "de";
}

/**
 * @brief Sets the language
 */
void I18n_setLanguage(const char *code)
{
    const LangIndex lang = (code && code[0] == 'e' && code[1] == 'n') ? LANG_EN : LANG_DE;
    if (lang == s_lang)
        return;
    s_lang = lang;
    I18n_onLanguageChanged();
}

// ===================================================================
// Direct lookups
// ===================================================================

/**
 * @brief Returns the text in a particular language
 */
const char *I18n_strLang(unsigned key, LangIndex lang)
{
    switch (I18N_KEY_MODULE(key))
    {
    case I18N_MODULE_COMMON:
        return i18n_getCommon((CommonKey)key, lang);
    case I18N_MODULE_RADIO:
        return i18n_getRadio((RadioKey)key, lang);
    case I18N_MODULE_MENU:
        return i18n_getMenu((MenuKey)key, lang);
    case I18N_MODULE_SETUP:
        return i18n_getSetup((SetupKey)key, lang);
    case I18N_MODULE_WEB:
        return i18n_getWeb((WebKey)key, lang);
    default:
        return "";
    }
}

/**
 * @brief Returns the translated text in the current language
 */
const char *I18n_str(unsigned key)
{
    return I18n_strLang(key, I18n_currentLang());
}

/**
 * @brief Returns the number of keys in a module
 */
size_t I18n_keyCount(I18nModule module)
{
    switch (module)
    {
    case I18N_MODULE_COMMON:
        return COMMON_KEY_COUNT;
    case I18N_MODULE_RADIO:
        return RADIO_KEY_COUNT;
    case I18N_MODULE_MENU:
        return MENU_KEY_COUNT;
    case I18N_MODULE_SETUP:
        return SETUP_KEY_COUNT;
    case I18N_MODULE_WEB:
        return WEB_KEY_COUNT;
    default:
        return 0;
    }
}

// ===================================================================
// Formatting
// ===================================================================

/**
 * @brief Formats a translated text with placeholders
 */
size_t I18n_format(char *dst, size_t dstSize, unsigned key, ...)
{
    if (!dst || dstSize == 0)
        return 0;

    va_list args;
    va_start(args, key);
    const int n = vsnprintf(dst, dstSize, I18n_str(key), args);
    va_end(args);

    if (n < 0)
    {
        dst[0] = '\0';
        return 0;
    }
    return (size_t)n < dstSize ? (size_t)n : dstSize - 1;
}

// ===================================================================
// Language change
// ===================================================================

/**
 * @brief Signals that the language has been changed
 */
void I18n_onLanguageChanged(void)
{
    s_dirty = true;
}

/**
 * @brief Checks and clears the flag for a language change
 */
bool I18n_consumeLanguageChanged(void)
{
    const bool dirty = s_dirty;
    s_dirty = false;
    return dirty;
}

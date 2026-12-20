/*
 * TheXTech - A platform game engine ported from old source code for VB6
 *
 * Copyright (c) 2009-2011 Andrew Spinks, original VB6 code
 * Copyright (c) 2020-2026 Vitaly Novichkov <admin@wohlnet.ru>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

// included in config_main.cpp

#pragma once
#ifndef CONFIG_IMPL_HPP
#define CONFIG_IMPL_HPP

#include <set>

#include <fmt_format_ne.h>
#include <IniProcessor/ini_processing.h>

#include "config/config_base.hpp"
#include "main/screen_textentry.h"
#include "game_main.h"

#include "core/language.h"
#include "core/window.h"
#include "fontman/font_manager.h"

#include "main/translate.h"
#include "main/menu_main.h"

// config_base.cpp
extern ConfigSetLevel g_configWriteLevel;

// config_main.cpp
extern bool g_configInTransaction;
extern std::set<BaseConfigOption_t<true>*> g_configModified;

// implementation for ConfigOption_t<true, value_t>

template<class value_t>
bool ConfigOption_t<true, value_t>::operator==(const BaseConfigOption_t<true>& o) const
{
    const ConfigOption_t<true, value_t>* other = dynamic_cast<const ConfigOption_t<true, value_t>*>(&o);

    if(!other)
        return false;

    if(!is_set() || !other->is_set())
        return false;

    return this->m_value == other->m_value;
}

template<class value_t>
bool ConfigOption_t<true, value_t>::rotate_left()
{
    return BaseConfigOption_t<true>::rotate_left();
}

template<class value_t>
bool ConfigOption_t<true, value_t>::rotate_right()
{
    return BaseConfigOption_t<true>::rotate_right();
}

template<class value_t>
bool ConfigOption_t<true, value_t>::change()
{
    return BaseConfigOption_t<true>::change();
}

template<class value_t>
const ConfigOption_t<true, value_t>& ConfigOption_t<true, value_t>::operator=(value_t value)
{
    if(g_configWriteLevel < m_set)
        return *this;

    m_set = g_configWriteLevel;

    if(m_value != value)
    {
        m_value = value;
        _on_change();
    }

    return *this;
}

// force the compiler to instantiate these
template const ConfigOption_t<true, bool>& ConfigOption_t<true, bool>::operator=(bool value);
template const ConfigOption_t<true, int>& ConfigOption_t<true, int>::operator=(int value);
template const ConfigOption_t<true, std::pair<int, int>>& ConfigOption_t<true, std::pair<int, int>>::operator=(std::pair<int, int> value);
template const ConfigOption_t<true, std::string>& ConfigOption_t<true, std::string>::operator=(std::string value);

template<class value_t>
void ConfigOption_t<true, value_t>::set_from_default(ConfigSetLevel level)
{
    if(level < m_set)
        return;

    if(!m_base)
        return;

    const ConfigOption_t<false, value_t>* base = dynamic_cast<const ConfigOption_t<false, value_t>*>(m_base);

    if(!base)
        return;

    *this = base->m_default_value;

    m_set = level;
}

template<class value_t>
void ConfigOption_t<true, value_t>::disable_bugfixes(ConfigSetLevel level)
{
    if(level < m_set)
        return;

    if(!m_base)
        return;

    const ConfigOption_t<false, value_t>* base = dynamic_cast<const ConfigOption_t<false, value_t>*>(m_base);

    if(!base)
        return;

    if(g_config.playstyle == Config_t::MODE_MODERN)
        return;

    if(base->m_compat_info.mode == CompatClass::pure_preference)
        return;

    if(g_config.playstyle != Config_t::MODE_VANILLA && base->m_compat_info.mode == CompatClass::critical_update)
        return;

    *this = base->m_compat_info.prev_value;

    m_set = level;
}

template<class value_t>
void ConfigOption_t<true, value_t>::update_from_ini(IniProcessing* ini, ConfigSetLevel level)
{
    if(level < m_set)
        return;

    if(!ini || !m_base || !m_base->m_internal_name)
        return;

    if(!ini->hasKey(m_base->m_internal_name))
        return;

    value_t read_value{};
    ini->read(m_base->m_internal_name, read_value, read_value);

    *this = read_value;
    m_set = level;
}

template<class value_t>
void ConfigOption_t<true, value_t>::update_from_compat(CompatMode compat_mode, ConfigSetLevel level)
{
    if(level < m_set)
        return;

    if(!m_base)
        return;

    const ConfigOption_t<false, value_t>* base = dynamic_cast<const ConfigOption_t<false, value_t>*>(m_base);

    if(!base)
        return;

    if(base->m_compat_info.mode == CompatClass::pure_preference)
        return;

    bool use_modern = (base->m_compat_info.mode == CompatClass::critical_update && compat_mode < CompatMode::smbx64)
        || (base->m_compat_info.mode == CompatClass::standard_update && compat_mode < CompatMode::classic);

    if(use_modern)
        *this = base->m_default_value;
    else
        *this = base->m_compat_info.prev_value;

    m_set = level;
}

template<class value_t>
void ConfigOption_t<true, value_t>::update_from(const BaseConfigOption_t<true>& o, ConfigSetLevel level)
{
    if(level < m_set)
        return;

    const ConfigOption_t<true, value_t>* o_conv = dynamic_cast<const ConfigOption_t<true, value_t>*>(&o);

    if(!o_conv)
        return;

    if(!o_conv->is_set())
        return;

    *this = (value_t)*o_conv;
    m_set = level;
}

template<class value_t>
void ConfigOption_t<true, value_t>::save_to_ini(IniProcessing* ini)
{
    if(!ini || !m_base || !m_base->m_internal_name)
        return;

    if(is_set())
        ini->setValue(m_base->m_internal_name, m_value);
    else
        ini->clearValue(m_base->m_internal_name);
}

template<class value_t>
const std::string& ConfigOption_t<true, value_t>::get_display_value(std::string& out) const
{
    out = std::to_string(m_value);
    return out;
}

// specializer for strings
template<>
bool ConfigOption_t<true, std::string>::change()
{
    if(!m_base)
        return false;

    static ConfigOption_t<true, std::string>* changed_opt;
    changed_opt = this;

    TextEntryScreen::Init(m_base->m_display_name, [](){
        changed_opt->m_value = TextEntryScreen::Text;

        if(!changed_opt->is_set())
            changed_opt->m_set = ConfigSetLevel::set;

        changed_opt->_on_change();
    }, m_value);

    return true;
}


template<>
const std::string& ConfigOption_t<true, std::string>::get_display_value(std::string& out) const
{
    if(m_value.empty())
        return (out = "<NONE>");

    out = m_value;
    return out;
}

// specializer for resolution
template<>
const std::string& ConfigOption_t<true, std::pair<int, int>>::get_display_value(std::string& out) const
{
    out = fmt::sprintf_ne("%dx%d", m_value.first, m_value.second);
    return out;
}

template<>
void ConfigOption_t<true, std::pair<int, int>>::update_from_ini(IniProcessing* ini, ConfigSetLevel level)
{
    if(level < m_set)
        return;

    if(!ini || !m_base || !m_base->m_internal_name)
        return;

    if(!ini->hasKey(m_base->m_internal_name))
        return;

    std::string read_value;
    ini->read(m_base->m_internal_name, read_value, read_value);

    int arg1, h;
    int argcount = sscanf(read_value.c_str(), "%dx%d", &arg1, &h);

    if(argcount < 1)
        return;

    if(argcount == 2)
        *this = {arg1, h};
    else
        *this = {0, arg1};

    m_set = level;
}

template<>
void ConfigOption_t<true, std::pair<int, int>>::save_to_ini(IniProcessing* ini)
{
    if(!ini || !m_base || !m_base->m_internal_name)
        return;

    if(is_set())
    {
        std::string out = fmt::sprintf_ne("%dx%d", m_value.first, m_value.second);
        ini->setValue(m_base->m_internal_name, out);
    }
    else
        ini->clearValue(m_base->m_internal_name);
}

// specializer for the bitblit triple
template<>
const std::string& ConfigOption_t<true, std::array<uint8_t, 3>>::get_display_value(std::string& out) const
{
    out = fmt::sprintf_ne("%u,%u,%u", (unsigned)m_value[0], (unsigned)m_value[1], (unsigned)m_value[2]);
    return out;
}

template<>
void ConfigOption_t<true, std::array<uint8_t, 3>>::update_from_ini(IniProcessing* ini, ConfigSetLevel level)
{
    if(!ini || !m_base || !m_base->m_internal_name)
        return;

    if(!ini->hasKey(m_base->m_internal_name))
        return;

    *this = {0, 0, 0};

    m_set = level;
}

template<>
void ConfigOption_t<true, std::array<uint8_t, 3>>::save_to_ini(IniProcessing* ini)
{
    if(!ini || !m_base || !m_base->m_internal_name)
        return;

    if(is_set())
    {
        ini->setValue(m_base->m_internal_name, "unimplemented");
    }
    else
        ini->clearValue(m_base->m_internal_name);
}

// specialized implementation for ConfigOption_t<true, bool>

template<>
bool ConfigOption_t<true, bool>::rotate_left()
{
    m_value = !m_value;

    if(!is_set())
        m_set = ConfigSetLevel::set;

    _on_change();

    return true;
}

template<>
bool ConfigOption_t<true, bool>::rotate_right()
{
    return rotate_left();
}

template<>
const std::string& ConfigOption_t<true, bool>::get_display_value(std::string& out) const
{
    if(FontManager::hasTtfSupport())
        out = m_value ? "✓" : "×";
    else
        out = m_value ? "+" : "-";

    return out;
}


// implementation for ConfigEnumOption_t<false, value_t>

template<class value_t>
void ConfigEnumOption_t<false, value_t>::make_translation(XTechTranslate& translate, const char* cur_section_id)
{
    if((ConfigOption_t<false, value_t>::m_scope & Options_t::Scope::MakeTranslation) == 0)
        return;

    XTechTranslate::insert(translate.m_engineMap, fmt::sprintf_ne("menu.options.%s.%s._name", cur_section_id, m_internal_name), &m_display_name);

    // some obscure behavior of the GCC version in Ubuntu 16.04 necessitates qualifying m_display_tooltip with the base class scope
    if(!BaseConfigOption_t<false>::m_display_tooltip.empty())
        XTechTranslate::insert(translate.m_engineMap, fmt::sprintf_ne("menu.options.%s.%s._tooltip", cur_section_id, m_internal_name), &m_display_tooltip);

    for(auto& value : m_enum_values)
    {
        if(!value.m_is_translatable)
            continue;

        if(!value.m_display_name.empty())
            XTechTranslate::insert(translate.m_engineMap, fmt::sprintf_ne("menu.options.%s.%s.%s", cur_section_id, m_internal_name, value.m_internal_name), &value.m_display_name);

        if(!value.m_display_tooltip.empty())
            XTechTranslate::insert(translate.m_engineMap, fmt::sprintf_ne("menu.options.%s.%s.%s-tip", cur_section_id, m_internal_name, value.m_internal_name), &value.m_display_tooltip);
    }
}


// implementation for ConfigEnumOption_t<true, value_t>

template<class value_t>
void ConfigEnumOption_t<true, value_t>::update_from_ini(IniProcessing* ini, ConfigSetLevel level)
{
    if(level < m_set)
        return;

    if(!ini || !m_base || !m_base->m_internal_name)
        return;

    const ConfigEnumOption_t<false, value_t>* base = dynamic_cast<const ConfigEnumOption_t<false, value_t>*>(m_base);

    if(!base)
        return;

    if(!ini->hasKey(base->m_internal_name))
        return;

    std::string key_name;
    ini->read(base->m_internal_name, key_name, key_name);

    for(const ConfigEnumValueInfo_t<value_t>& val : base->m_enum_values)
    {
        if(!strcmp(key_name.c_str(), val.m_internal_name))
        {
            ConfigOption_t<true, value_t>::operator=(val.m_value);
            m_set = level;
            return;
        }
    }

    ConfigOption_t<true, value_t>::operator=(base->m_default_value);
    m_set = level;
}

template<class value_t>
void ConfigEnumOption_t<true, value_t>::save_to_ini(IniProcessing* ini)
{
    if(!ini || !m_base || !m_base->m_internal_name)
        return;

    if(!is_set())
    {
        ini->clearValue(m_base->m_internal_name);
        return;
    }

    const ConfigEnumOption_t<false, value_t>* base = dynamic_cast<const ConfigEnumOption_t<false, value_t>*>(m_base);

    if(!base)
        return;

    for(const ConfigEnumValueInfo_t<value_t>& val : base->m_enum_values)
    {
        if((value_t)*this == val.m_value)
        {
            ini->setValue(base->m_internal_name, val.m_internal_name);
            return;
        }
    }

    ConfigOption_t<true, value_t>::save_to_ini(ini);
}

template<class value_t>
bool ConfigEnumOption_t<true, value_t>::rotate_left()
{
    const ConfigEnumOption_t<false, value_t>* base = dynamic_cast<const ConfigEnumOption_t<false, value_t>*>(m_base);

    if(!base || base->m_enum_values.size() > 255)
        return false;

    uint8_t found_i = 0;

    for(uint8_t i = 0; i < base->m_enum_values.size(); i++)
    {
        if((value_t)*this == base->m_enum_values[i].m_value)
        {
            found_i = i;
            break;
        }
    }

    uint8_t current_i = found_i;

    // loop until we find one with a display name -> not an alias
    do
    {
        if(current_i == 0)
            current_i = base->m_enum_values.size();

        current_i--;
    }
    while(base->m_enum_values[current_i].m_display_name.empty() && current_i != found_i);

    // possibly misconfigured
    if(current_i == found_i)
    {
        pLogDebug("Cycled through enum option [%s] without finding new value", base->m_display_name.c_str());
        return false;
    }

    m_value = base->m_enum_values[current_i].m_value;

    if(!is_set())
        m_set = ConfigSetLevel::set;

    _on_change();

    return true;
}

template<class value_t>
bool ConfigEnumOption_t<true, value_t>::rotate_right()
{
    const ConfigEnumOption_t<false, value_t>* base = dynamic_cast<const ConfigEnumOption_t<false, value_t>*>(m_base);

    if(!base || base->m_enum_values.size() > 255)
        return false;

    uint8_t found_i = 0;

    for(uint8_t i = 0; i < base->m_enum_values.size(); i++)
    {
        if((value_t)*this == base->m_enum_values[i].m_value)
        {
            found_i = i;
            break;
        }
    }

    uint8_t current_i = found_i;

    // loop until we find one with a display name -> not an alias
    do
    {
        current_i++;

        if(current_i == base->m_enum_values.size())
            current_i = 0;
    }
    while(base->m_enum_values[current_i].m_display_name.empty() && current_i != found_i);

    // possibly misconfigured
    if(current_i == found_i)
    {
        pLogDebug("Cycled through enum option [%s] without finding new value", base->m_display_name.c_str());
        return false;
    }

    m_value = base->m_enum_values[current_i].m_value;

    if(!is_set())
        m_set = ConfigSetLevel::set;

    _on_change();

    return true;
}

template<class value_t>
const std::string& ConfigEnumOption_t<true, value_t>::get_display_value(std::string& out) const
{
    const ConfigEnumOption_t<false, value_t>* base = dynamic_cast<const ConfigEnumOption_t<false, value_t>*>(m_base);

    if(!base)
        return out = "INVALID";

    bool found = false;

    for(const ConfigEnumValueInfo_t<value_t>& val : base->m_enum_values)
    {
        if((value_t)*this == val.m_value)
        {
            if(!val.m_display_name.empty())
                out = val.m_display_name;
            else if(val.m_internal_name)
                out = val.m_internal_name;
            else
                continue;

            found = true;
            break;
        }
    }

    if(!found)
        ConfigOption_t<true, value_t>::get_display_value(out);

    return out;
}

template<class value_t>
const std::string& ConfigEnumOption_t<true, value_t>::get_value_tooltip(std::string& out) const
{
    const ConfigEnumOption_t<false, value_t>* base = dynamic_cast<const ConfigEnumOption_t<false, value_t>*>(m_base);

    if(!base)
        return out = "";

    for(const ConfigEnumValueInfo_t<value_t>& val : base->m_enum_values)
    {
        if((value_t)*this == val.m_value)
        {
            if(!val.m_display_tooltip.empty())
                return out = val.m_display_tooltip;
            else
                return out = "";
        }
    }

    return out = "";
}


// implementation for ConfigRangeOption_t<true, value_t>

template<class value_t>
bool ConfigRangeOption_t<true, value_t>::rotate_left()
{
    const ConfigRangeOption_t<false, value_t>* base = dynamic_cast<const ConfigRangeOption_t<false, value_t>*>(m_base);

    if(!base)
        return false;

    m_value -= base->m_range_info.step;
    if(m_value < base->m_range_info.min)
        m_value = base->m_range_info.max;

    if(!is_set())
        m_set = ConfigSetLevel::set;

    _on_change();

    return true;
}

template<class value_t>
bool ConfigRangeOption_t<true, value_t>::rotate_right()
{
    const ConfigRangeOption_t<false, value_t>* base = dynamic_cast<const ConfigRangeOption_t<false, value_t>*>(m_base);

    if(!base)
        return false;

    m_value += base->m_range_info.step;
    if(m_value > base->m_range_info.max)
        m_value = base->m_range_info.min;

    if(!is_set())
        m_set = ConfigSetLevel::set;

    _on_change();

    return true;
}


// implementation for ConfigLanguage_t<true>

bool ConfigLanguage_t<true>::rotate_left()
{
    std::string old_value = m_value;
    XLanguage::rotateLanguage(m_value, -1);

    if(m_value == old_value)
        return false;

    if(!is_set())
        m_set = ConfigSetLevel::set;

    _on_change();

    return true;
}

bool ConfigLanguage_t<true>::rotate_right()
{
    std::string old_value = m_value;
    XLanguage::rotateLanguage(m_value, 1);

    if(m_value == old_value)
        return false;

    if(!is_set())
        m_set = ConfigSetLevel::set;

    _on_change();

    return true;
}

bool ConfigLanguage_t<true>::change()
{
    return rotate_right();
}

const std::string& ConfigLanguage_t<true>::get_display_value(std::string& out) const
{
    out = g_mainMenu.languageName;
    out += " (";
    out += m_value;
    out += ")";

    return out;
}


// implementation for ConfigFullscreenRes_t<true>
#ifdef RENDER_FULLSCREEN_TYPES_SUPPORTED

size_t ConfigFullscreenRes_t<true>::find_cur_index()
{
    const std::vector<AbstractWindow_t::VideoModeRes>& res = g_window->getAvailableVideoResolutions();

    for(size_t i = 0; i < res.size(); i++)
    {
        if(res[i].w == m_value.first && res[i].h == m_value.second)
            return i;
    }

    return res.size();
}

bool ConfigFullscreenRes_t<true>::rotate_left()
{
    const std::vector<AbstractWindow_t::VideoModeRes>& res = g_window->getAvailableVideoResolutions();

    value_t old_value = m_value;

    if(res.size() == 0)
        return false;

    size_t new_idx = find_cur_index() - 1;
    if(new_idx >= res.size())
        new_idx = res.size() - 1;

    m_value.first = res[new_idx].w;
    m_value.second = res[new_idx].h;

    if(m_value == old_value)
        return false;

    if(!is_set())
        m_set = ConfigSetLevel::set;

    _on_change();

    return true;
}

bool ConfigFullscreenRes_t<true>::rotate_right()
{
    const std::vector<AbstractWindow_t::VideoModeRes>& res = g_window->getAvailableVideoResolutions();

    value_t old_value = m_value;

    if(res.size() == 0)
        return false;

    size_t new_idx = find_cur_index() + 1;
    if(new_idx >= res.size())
        new_idx = 0;

    m_value.first = res[new_idx].w;
    m_value.second = res[new_idx].h;

    if(m_value == old_value)
        return false;

    if(!is_set())
        m_set = ConfigSetLevel::set;

    _on_change();

    return true;
}

bool ConfigFullscreenRes_t<true>::change()
{
    return rotate_right();
}

#endif // #ifdef RENDER_FULLSCREEN_TYPES_SUPPORTED


// implementation for ConfigSetupEnum_t<true>
const std::string& ConfigSetupEnum_t<true>::get_display_value(std::string& out) const
{
    ConfigEnumOption_t<true, int>::get_display_value(out);

#ifndef RENDER_CUSTOM
    const ConfigEnumOption_t<false, int>* base = dynamic_cast<const ConfigEnumOption_t<false, int>*>(m_base);

    // special case for "auto" values (always 0)
    if(base && m_value == 0 && obtained > 0)
    {
        out += " (";

        for(const ConfigEnumValueInfo_t<int>& val : base->m_enum_values)
        {
            if(obtained == val.m_value)
            {
                if(!val.m_display_name.empty())
                    out += val.m_display_name;
                else if(val.m_internal_name)
                    out += val.m_internal_name;
                else
                    continue;

                break;
            }
        }

        out += ")";
    }
#endif

    return out;
}


// implementation for ConfigEnumOption_t<true, value_t>

// implementation for ConfigSection_t<true>

ConfigSection_t<true>::ConfigSection_t(_Config_t<true>* parent, uint8_t scope,
        const char* internal_name, const char* display_name, const char* display_tooltip) :
        BaseConfigOption_t<true>(parent)
{
    (void)internal_name; (void)display_name; (void)display_tooltip; (void)scope;

    if(!parent->m_base)
        return;
    if((size_t)m_index >= parent->m_base->m_options.size())
        return;
    m_base = dynamic_cast<ConfigSection_t<false>*>(parent->m_base->m_options[m_index]);
}

void ConfigSection_t<true>::update_from_ini(IniProcessing* ini, ConfigSetLevel level)
{
    (void)level;

    if(!ini || !m_base)
        return;

    ini->endGroup();
    ini->beginGroup(m_base->m_internal_name);
}

// implementation for ConfigSubSection_t<true>

ConfigSubSection_t<true>::ConfigSubSection_t(_Config_t<true>* parent,
        const char* internal_name, const char* display_name, const char* display_tooltip) :
        BaseConfigOption_t(parent)
{
    (void)internal_name; (void)display_name; (void)display_tooltip;

    if(!parent->m_base)
        return;
    if((size_t)m_index >= parent->m_base->m_options.size())
        return;
    m_base = dynamic_cast<ConfigSubSection_t<false>*>(parent->m_base->m_options[m_index]);
}

#endif // #CONFIG_IMPL_HPP

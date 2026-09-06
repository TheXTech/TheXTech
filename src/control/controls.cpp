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

#include <algorithm>

#include <AppPath/app_path.h>
#include <Utils/files.h>
#include <IniProcessor/ini_processing.h>

#ifdef PGE_FILE_PROC_SUPPORT
#   include "main/file_proc.h"
#endif

#include "../config.h"
#include "../controls.h"
#include "../main/record.h"
#include "../main/speedrunner.h"
#include "message.h"
#include "change_res.h"

#include "core/render.h"
#include "core/window.h"

// for hotkeys screen
#include "main/menu_controls.h"
#include "../game_main.h"
#include "main/screen_textentry.h"
#include "main/screen_quickreconnect.h"
#include "main/cheat_code.h"
#include "main/menu_main.h"
#include "main/translate.h"
#include "main/game_strings.h"
#include "main/screen_asset_pack.h"
#include "../graphics.h"
#include "../frame_timer.h"

#include "control/controls_methods.h"
#include "control/controls_strings.h"

#include <Logger/logger.h>


Controls_t& operator|=(Controls_t& o1, const Controls_t& o2)
{
    o1.Up |= o2.Up;
    o1.Down |= o2.Down;
    o1.Left |= o2.Left;
    o1.Right |= o2.Right;

    o1.Jump |= o2.Jump;
    o1.AltJump |= o2.AltJump;

    o1.Run |= o2.Run;
    o1.AltRun |= o2.AltRun;

    o1.Drop |= o2.Drop;
    o1.Start |= o2.Start;

    return o1;
}

ControlsStrings_t g_controlsStrings;


namespace Controls
{

std::vector<InputMethod*> g_InputMethods;
std::vector<InputMethodType*> g_InputMethodTypes;
bool g_renderTouchscreen = false;
static PauseCode s_requestedPause = PauseCode::None;
HotkeysPressed_t g_hotkeysPressed;
static HotkeysPressed_t s_hotkeysPressedOld;
bool g_disallowHotkeys = false;

std::array<Controls_t, maxLocalPlayers> g_RawControls;

std::array<std::string, PlayerControls::Buttons::MAX> PlayerControls::g_button_name_UI;
std::array<std::string, CursorControls::Buttons::MAX> CursorControls::g_button_name_UI;
std::array<std::string, EditorControls::Buttons::MAX> EditorControls::g_button_name_UI;
std::array<std::string, Hotkeys::Buttons::MAX> Hotkeys::g_button_name_UI;

void Hotkeys::Activate(size_t i, int player)
{
    if(g_disallowHotkeys || g_pollingInput)
        return;

    g_disallowHotkeys = true;

    switch(i)
    {
#ifndef RENDER_FULLSCREEN_ALWAYS
    case Buttons::Fullscreen:
        ChangeScreen();
        return;
#endif

#ifdef USE_SCREENSHOTS_AND_RECS
    case Buttons::Screenshot:
        TakeScreen = true;
        return;
#endif

#ifdef PGE_ENABLE_VIDEO_REC
    case Buttons::RecordGif:
        XRender::toggleGifRecorder();
        return;
#endif

#ifdef DEBUG_BUILD
    case Buttons::ReloadLanguage:
    {
        ReloadTranslations();
        return;
    }
#endif

    case Buttons::VanillaCam:
        if(!GameMenu && !GameOutro && !LevelEditor && !BattleMode && !qScreen && (g_VanillaCam || l_screen->W != l_screen->canonical_screen().W || l_screen->H != l_screen->canonical_screen().H))
        {
            g_VanillaCam = !g_VanillaCam;
            SoundPause[SFX_Camera] = 0;
            PlaySoundMenu(SFX_Camera);
            UpdateInternalRes();
        }
        else
        {
            PlaySoundMenu(SFX_BlockHit);
        }

        return;

    case Buttons::DebugInfo:
        g_stats.next_page();
        return;

    case Buttons::EnterCheats:
        if(!GameMenu && !GameOutro && !LevelEditor && !BattleMode && !LoadingInProcess && !ScreenAssetPack::g_LoopActive)
            s_requestedPause = PauseCode::TextEntry;
        return;

    case Buttons::ToggleHUD:
        ShowOnScreenHUD = !ShowOnScreenHUD;
        return;

    case Buttons::LegacyPause:
        // handled elsewhere
        (void)player;
        return;

    default:
        return;
    }
}

/*====================================================*\
|| implementation for InputMethod                     ||
\*====================================================*/

InputMethod::~InputMethod() {}

// Used for battery, latency, etc
// If the char* member is dynamically generated, you MUST use an instance-owned buffer
// This will NOT be freed
// returning a null pointer is allowed
StatusInfo InputMethod::GetStatus()
{
    return StatusInfo();
}

// Optional function allowing developer to consume an SDL event (on SDL clients)
//     usually used for hotkeys or for connect/disconnect events.
// Called (1) in order of InputMethodTypes, then (2) in order of InputMethods
// Returns true if event is consumed, false if other InputMethodTypes and InputMethods
//     should receive it.
bool InputMethod::ConsumeEvent(const SDL_Event* ev)
{
    UNUSED(ev);
    return false;
}


/*====================================================*\
|| implementation for InputMethodProfile              ||
\*====================================================*/

InputMethodProfile::~InputMethodProfile() {}

void InputMethodProfile::SaveConfig_All(IniProcessing* ctl)
{
    if(this->Type->RumbleSupported())
        ctl->setValue("enable-rumble", this->m_rumbleEnabled);

    if(this->Type->PowerStatusSupported())
        ctl->setValue("show-power-status", this->m_showPowerStatus);

    ctl->setValue("alt-menu-controls", this->m_altMenuControls);

    this->SaveConfig(ctl);
}

void InputMethodProfile::LoadConfig_All(IniProcessing* ctl)
{
    if(this->Type->RumbleSupported())
        ctl->read("enable-rumble", this->m_rumbleEnabled, this->m_rumbleEnabled);

    if(this->Type->PowerStatusSupported())
        ctl->read("show-power-status", this->m_showPowerStatus, this->m_showPowerStatus);

    // defaults to false to avoid changes when users upgrade from earlier versions of TheXTech
    ctl->read("alt-menu-controls", this->m_altMenuControls, false);

    this->LoadConfig(ctl);
}

// How many per-type special options are there?
size_t InputMethodProfile::GetOptionCount()
{
    size_t shared_options_count = CommonOptions::COUNT;

    if(!this->Type->RumbleSupported())
        shared_options_count -= 1;

    if(!this->Type->PowerStatusSupported())
        shared_options_count -= 1;

    return shared_options_count + this->GetOptionCount_Custom();
}

// Methods to manage per-profile options
// It is guaranteed that none of these will be called if
// GetOptionCount() returns 0.
// get a char* describing the option
const char* InputMethodProfile::GetOptionName(size_t i)
{
    if(!this->Type->RumbleSupported() && (int)i >= CommonOptions::rumble)
        i += 1;

    if(!this->Type->PowerStatusSupported() && (int)i >= CommonOptions::show_power_status)
        i += 1;

    if(i >= CommonOptions::COUNT)
        return this->GetOptionName_Custom(i - CommonOptions::COUNT);

    if(i == CommonOptions::rumble)
        return g_mainMenu.controlsOptionRumble.c_str();
    else if(i == CommonOptions::show_power_status)
        return g_mainMenu.controlsOptionBatteryStatus.c_str();
    else if(i == CommonOptions::alt_menu_controls) // -V547 Should be here to fail when adding new enum fields
        return g_mainMenu.controlsOptionAltMenuControls.c_str();
    else
        return nullptr;
}
// get a char* describing the current option value
// must be allocated in static or instance memory
// WILL NOT be freed
const char* InputMethodProfile::GetOptionValue(size_t i)
{
    if(!this->Type->RumbleSupported() && (int)i >= CommonOptions::rumble)
        i += 1;

    if(!this->Type->PowerStatusSupported() && (int)i >= CommonOptions::show_power_status)
        i += 1;

    if(i >= CommonOptions::COUNT)
        return this->GetOptionValue_Custom(i - CommonOptions::COUNT);

    if(i == CommonOptions::rumble)
    {
        if(this->m_rumbleEnabled)
            return g_mainMenu.wordOn.c_str();
        else
            return g_mainMenu.wordOff.c_str();
    }
    else if(i == CommonOptions::show_power_status)
    {
        if(this->m_showPowerStatus)
            return g_mainMenu.wordShow.c_str();
        else
            return g_mainMenu.wordHide.c_str();
    }
    else if(i == CommonOptions::alt_menu_controls) // -V547 Should be here to fail when adding new enum fields
    {
        if(this->m_altMenuControls)
            return g_mainMenu.wordOn.c_str();
        else
            return g_mainMenu.wordOff.c_str();
    }
    else
        return nullptr;
}
// called when A is pressed; allowed to interrupt main game loop
bool InputMethodProfile::OptionChange(size_t i)
{
    if(!this->Type->RumbleSupported() && (int)i >= CommonOptions::rumble)
        i += 1;

    if(!this->Type->PowerStatusSupported() && (int)i >= CommonOptions::show_power_status)
        i += 1;

    if(i >= CommonOptions::COUNT)
        return this->OptionChange_Custom(i - CommonOptions::COUNT);

    if(i == CommonOptions::rumble)
    {
        this->m_rumbleEnabled = !this->m_rumbleEnabled;

        for(InputMethod* m : g_InputMethods)
        {
            if(!m || m->Profile != this)
                continue;

            if(this->m_rumbleEnabled)
                m->Rumble(200, .5);
        }

        return true;
    }
    else if(i == CommonOptions::show_power_status)
    {
        this->m_showPowerStatus = !this->m_showPowerStatus;
        return true;
    }
    else if(i == CommonOptions::alt_menu_controls) // -V547 Should be here to fail when adding new enum fields
    {
        this->m_altMenuControls = !this->m_altMenuControls;
        return true;
    }
    else
    {
        return false;
    }
}
// called when left is pressed
bool InputMethodProfile::OptionRotateLeft(size_t i)
{
    int i_proc = (int)i;

    if(!this->Type->RumbleSupported() && (int)i_proc >= CommonOptions::rumble)
        i_proc += 1;

    if(!this->Type->PowerStatusSupported() && (int)i_proc >= CommonOptions::show_power_status)
        i_proc += 1;

    if(i_proc >= CommonOptions::COUNT)
        return this->OptionRotateLeft_Custom(i_proc - CommonOptions::COUNT);

    return this->OptionChange(i);
}
// called when right is pressed
bool InputMethodProfile::OptionRotateRight(size_t i)
{
    int i_proc = (int)i;

    if(!this->Type->RumbleSupported() && (int)i_proc >= CommonOptions::rumble)
        i_proc += 1;

    if(!this->Type->PowerStatusSupported() && (int)i_proc >= CommonOptions::show_power_status)
        i_proc += 1;

    if(i_proc >= CommonOptions::COUNT)
        return this->OptionRotateRight_Custom(i_proc - CommonOptions::COUNT);

    return this->OptionChange(i);
}

// How many per-type special options are there?
size_t InputMethodProfile::GetOptionCount_Custom()
{
    return 0;
}

// get a nullable char* describing the option
const char* InputMethodProfile::GetOptionName_Custom(size_t i)
{
    UNUSED(i);
    return nullptr;
}
// get a nullable char* describing the current option value
// must be allocated in static or instance memory
const char* InputMethodProfile::GetOptionValue_Custom(size_t i)
{
    UNUSED(i);
    return nullptr;
}
// called when A is pressed; allowed to interrupt main game loop
bool InputMethodProfile::OptionChange_Custom(size_t i)
{
    UNUSED(i);
    return false;
}
// called when left is pressed
bool InputMethodProfile::OptionRotateLeft_Custom(size_t i)
{
    UNUSED(i);
    return false;
}
// called when right is pressed
bool InputMethodProfile::OptionRotateRight_Custom(size_t i)
{
    UNUSED(i);
    return false;
}

/*====================================================*\
|| implementation for InputMethodType                 ||
\*====================================================*/

InputMethodType::~InputMethodType()
{
    for(InputMethodProfile* p : this->m_profiles)
        delete p;

    this->m_profiles.clear();
}

const std::string& InputMethodType::LocalName() const
{
    return this->Name;
}

std::vector<InputMethodProfile*> InputMethodType::GetProfiles()
{
    return this->m_profiles;
}

InputMethodProfile* InputMethodType::AddProfile()
{
    InputMethodProfile* profile = this->AllocateProfile();

    if(!profile)
        return nullptr;

    profile->Type = this;
    this->m_profiles.push_back((InputMethodProfile*) profile);
    profile->Name = this->LocalName() + " " + std::to_string(this->m_profiles.size());

    return profile;
}

// be extremely careful never to delete a profile that is in use
bool InputMethodType::DeleteProfile(InputMethodProfile* profile, const std::vector<InputMethod*>& active_methods)
{
    if(!profile)
        return false;

    // delete from m_profiles
    std::vector<InputMethodProfile*>::iterator loc = std::find(this->m_profiles.begin(), this->m_profiles.end(), profile);

    if(loc == this->m_profiles.end())
        return false;

    for(InputMethod* method : active_methods)
    {
        if(!method)
            continue;

        if(method->Profile == profile)
            DeleteInputMethod(method);
    }

    for(int i = 0; i < maxLocalPlayers; i++)
    {
        if(this->m_defaultProfiles[i] == profile)
        {
            // m_defaultProfiles is nullable, so this is okay
            this->m_defaultProfiles[i] = nullptr;
        }
    }

    if(!this->DeleteProfile_Custom(profile, active_methods))
        return false;

    this->m_profiles.erase(loc);

    // deallocate
    delete profile;

    return true;
}

bool InputMethodType::ClearProfiles(const std::vector<InputMethod*>& active_methods)
{
    // clear existing profiles safely
    size_t i = 0;

    while(i < this->m_profiles.size())
    {
        // only increment the index when deletion fails
        if(!this->DeleteProfile(this->m_profiles[i], active_methods))
            i++;
    }

    // succeeded if all were cleared successfully
    return (i == 0);
}

bool InputMethodType::SetProfile(InputMethod* method, int player_no, InputMethodProfile* profile, const std::vector<InputMethod*>& active_methods)
{
    if(player_no < 0 || player_no >= maxLocalPlayers || !profile)
        return false;

    if(!this->TestProfileType(profile))
        return false;

    if(!this->SetProfile_Custom(method, player_no, profile, active_methods))
        return false;

    this->SetDefaultProfile(player_no, profile);
    method->Profile = profile;

    return true;
}

void InputMethodType::SetDefaultProfile(int player_no, InputMethodProfile* profile)
{
    if(player_no < 0 || player_no >= maxLocalPlayers || !profile)
        return;

    this->m_defaultProfiles[player_no] = profile;
}

InputMethodProfile* InputMethodType::GetDefaultProfile(int player_no)
{
    if(player_no < 0 || player_no >= maxLocalPlayers)
        return nullptr;

    // still possibly a null pointer
    return this->m_defaultProfiles[player_no];
}

void InputMethodType::SaveConfig(IniProcessing* ctl)
{
    ctl->beginGroup(this->Name);
    this->SaveConfig_Custom(ctl);

    // save the number of profiles
    ctl->setValue("n-profiles", this->m_profiles.size());

    // save the default (most recent) profile for each player
    for(int i = 0; i < maxLocalPlayers; i++)
    {
        InputMethodProfile* default_profile = this->m_defaultProfiles[i];
        std::string default_profile_key = "default-profile-" + std::to_string(i + 1);

        if(default_profile == nullptr)
        {
            ctl->setValue(default_profile_key.c_str(), -1);
            continue;
        }

        std::vector<InputMethodProfile*>::iterator loc = std::find(this->m_profiles.begin(), this->m_profiles.end(), default_profile);
        size_t index = loc - this->m_profiles.begin();

        if(index == this->m_profiles.size())
            ctl->setValue(default_profile_key.c_str(), -1);
        else
            ctl->setValue(default_profile_key.c_str(), index);
    }

    ctl->endGroup();

    // save each profile
    for(size_t i = 0; i < this->m_profiles.size(); i++)
    {
        ctl->beginGroup(this->Name + "-" + std::to_string(i + 1));
        ctl->setValue("name", this->m_profiles[i]->Name);
        this->m_profiles[i]->SaveConfig_All(ctl);
        ctl->endGroup();
    }
}

void InputMethodType::LoadConfig(IniProcessing* ctl)
{
    int n_profiles;
    int n_existing = (int)this->m_profiles.size(); // should usually be zero

    ctl->beginGroup(this->Name);
    ctl->read("n-profiles", n_profiles, 2);
    ctl->endGroup();

    for(int i = 0; i < n_profiles; i++)
    {
        std::string group_name = this->Name + "-" + std::to_string(i + n_existing + 1);

        // look for legacy profile if there is no modern profile
        if(!ctl->contains(group_name))
        {
            if(!this->LegacyName.empty())
            {
                group_name = "player-" + std::to_string(i + 1) + "-" + this->LegacyName;

                if(!ctl->contains(group_name))
                    continue;
            }
            else
                continue;
        }

        // found a profile in the INI, now allocate and load it
        InputMethodProfile* new_profile = this->AddProfile();

        if(new_profile)
        {
            ctl->beginGroup(group_name);
            new_profile->LoadConfig_All(ctl);
            ctl->read("name", new_profile->Name, this->LocalName() + " " + std::to_string(i + n_existing + 1));
            ctl->endGroup();
        }
    }

    // load the default recent profile for each player
    ctl->beginGroup(this->Name);

    for(int i = 0; i < maxLocalPlayers; i++)
    {
        std::string default_profile_key = "default-profile-" + std::to_string(i + 1);
        int index;
        ctl->read(default_profile_key.c_str(), index, -1);

        if(index == -1)
        {
            this->m_defaultProfiles[i] = nullptr;
        }
        else
        {
            index += n_existing;
            if(index < (int)this->m_profiles.size())
                this->m_defaultProfiles[i] = this->m_profiles[index];
            else
            {
                pLogWarning("Attempt to get the profile index %d out of range (m_profiles size: %d)", index, (int)this->m_profiles.size());
                this->m_defaultProfiles[i] = nullptr;
            }
        }
    }

    this->LoadConfig_Custom(ctl);
    ctl->endGroup();
}

// optionally overriden methods

bool InputMethodType::ConsumeEvent(const SDL_Event* ev)
{
    UNUSED(ev);
    return false;
}

bool InputMethodType::SetProfile_Custom(InputMethod* method, int player_no, InputMethodProfile* profile, const std::vector<InputMethod*>& active_methods)
{
    (void)active_methods;

    if(!method || !profile || player_no < 0 || player_no >= maxLocalPlayers)
        return false;

    return true;
}

bool InputMethodType::DeleteProfile_Custom(InputMethodProfile* profile, const std::vector<InputMethod*>& active_methods)
{
    UNUSED(profile);
    UNUSED(active_methods);
    return true;
}

// How many per-type special options are there?
size_t InputMethodType::GetOptionCount()
{
    return 0;
}

// get a nullable char* describing the option
const char* InputMethodType::GetOptionName(size_t i)
{
    UNUSED(i);
    return nullptr;
}
// get a nullable char* describing the current option value
// must be allocated in static or instance memory
const char* InputMethodType::GetOptionValue(size_t i)
{
    UNUSED(i);
    return nullptr;
}
// called when A is pressed; allowed to interrupt main game loop
bool InputMethodType::OptionChange(size_t i)
{
    UNUSED(i);
    return false;
}
// called when left is pressed
bool InputMethodType::OptionRotateLeft(size_t i)
{
    UNUSED(i);
    return false;
}
// called when right is pressed
bool InputMethodType::OptionRotateRight(size_t i)
{
    UNUSED(i);
    return false;
}

void InputMethodType::SaveConfig_Custom(IniProcessing* ctl)
{
    UNUSED(ctl);
    // must be implemented if user has created special options
    SDL_assert_release(this->GetOptionCount() == 0);
}
void InputMethodType::LoadConfig_Custom(IniProcessing* ctl)
{
    UNUSED(ctl);
    // must be implemented if user has created special options
    SDL_assert_release(this->GetOptionCount() == 0);
}

/*====================================================*\
|| implementation for global functions                ||
\*====================================================*/

void InitStrings()
{
    // initialize the strings for localization
    for(size_t i = 0; i < PlayerControls::n_buttons; i++)
        PlayerControls::g_button_name_UI[i] = PlayerControls::GetButtonName_UI_Init(i);

    for(size_t i = 0; i < CursorControls::n_buttons; i++)
        CursorControls::g_button_name_UI[i] = CursorControls::GetButtonName_UI_Init(i);

    for(size_t i = 0; i < EditorControls::n_buttons; i++)
        EditorControls::g_button_name_UI[i] = EditorControls::GetButtonName_UI_Init(i);

    for(size_t i = 0; i < Hotkeys::n_buttons; i++)
        Hotkeys::g_button_name_UI[i] = Hotkeys::GetButtonName_UI_Init(i);
}

/*====================================================*\
||                                                    ||
||         ADD EVERY NEW INPUT METHOD HERE,           ||
||           IF SUPPORTED AT COMPILE TIME             ||
||                                                    ||
\*====================================================*/

// allocate InputMethodTypes according to system configuration
void Init()
{
#ifdef INPUT_3DS_H
    g_InputMethodTypes.push_back(new InputMethodType_3DS);
#endif
#ifdef INPUT_WII_H
    g_InputMethodTypes.push_back(new InputMethodType_Wii);
#endif
#ifdef INPUT_WII_GC_H
    g_InputMethodTypes.push_back(new InputMethodType_GameCube);
#endif
#ifdef INPUT_16M_H
    g_InputMethodTypes.push_back(new InputMethodType_16M);
#endif
#ifdef KEYBOARD_H
    g_InputMethodTypes.push_back(new InputMethodType_Keyboard);
#endif
#ifdef JOYSTICK_H
    g_InputMethodTypes.push_back(new InputMethodType_Joystick);
#endif
#ifdef TOUCHSCREEN_H
    g_InputMethodTypes.push_back(new InputMethodType_TouchScreen);
#endif

    InitStrings();

    // not yet ready for prime time
    // g_InputMethodTypes.push_back(new InputMethodType_Duplicate);
    for(size_t i = 0; i < Hotkeys::n_buttons; i++)
    {
        g_hotkeysPressed[i] = -1;
        s_hotkeysPressedOld[i] = -1;
    }
}

void Quit()
{
    ClearInputMethods();

    for(InputMethodType* type : g_InputMethodTypes)
        delete type;

    g_InputMethodTypes.clear();
}

// (for SDL clients) process SDL_Event using active InputMethodTypes
// return true if successfully processed, false if unrecognized
bool ProcessEvent(const SDL_Event* ev)
{
    for(InputMethodType* type : g_InputMethodTypes)
    {
        if(type && type->ConsumeEvent(ev))
            return true;
    }

    for(InputMethod* method : g_InputMethods)
    {
        if(method && method->ConsumeEvent(ev))
            return true;
    }

    return false;
}

static Controls_t s_last_controls[maxNetplayPlayers + 1];

// 1. Calls the UpdateControlsPre hooks of loaded InputMethodTypes
//    a. Syncs hardware state as needed
// 2. Updates Player and Editor controls by calling currently bound InputMethods
//    a. May call or set changeScreen, frmMain.toggleGifRecorder, TakeScreen, g_stats.enabled, etc
// 3. Calls the UpdateControlsPost hooks of loaded InputMethodTypes
//    a. May call or set changeScreen, frmMain.toggleGifRecorder, TakeScreen, g_stats.enabled, etc
//    b. May update SharedControls or SharedCursor using hardcoded keys
// 4. Updates speedrun and recording modules
// 5. Resolves inconsistent control states (Left+Right, etc)
bool Update(bool check_lost_devices)
{
    bool okay = true;
    bool prev_okay = true;

    // reset per-frame state for SharedCursor
    SharedCursor.Move = false;
    SharedCursor.Primary = false;
    SharedCursor.Secondary = false;
    SharedCursor.Tertiary = false;
    SharedCursor.ScrollUp = false;
    SharedCursor.ScrollDown = false;
    // reset SharedControls
    SharedControls = SharedControls_t();

    // reset EditorControls
    ::EditorControls = EditorControls_t();

    for(InputMethodType* type : g_InputMethodTypes)
        type->UpdateControlsPre();

    Controls_t blankControls = Controls_t();

    for(int i = 0; i < l_screen->player_count; i++)
    {
        Controls_t newControls = blankControls;

        CursorControls_t& cursor = SharedCursor;
        EditorControls_t& editor = ::EditorControls;

        if(i < (int)g_InputMethods.size() && g_InputMethods[i])
        {
            InputMethod* method = g_InputMethods[i];

            if(!method->Update(l_screen->players[i], newControls, cursor, editor, g_hotkeysPressed) && check_lost_devices)
            {
                okay = false;
                DeleteInputMethod(method);
                // the method pointer is no longer valid
            }
        }
        else
            prev_okay = false;

        // push messages corresponding to controls press / release
        XMessage::PushControls(i, newControls);
    }

    for(InputMethodType* type : g_InputMethodTypes)
        type->UpdateControlsPost();

    // sync any messages
    XMessage::Tick();

    // update player controls based on message queue
    XMessage::Message m;
    while((m = XMessage::PopMessage()))
    {
        if(m.type == XMessage::Type::press || m.type == XMessage::Type::release)
        {
            if(m.screen >= maxNetplayClients || m.player >= maxLocalPlayers || m.message >= PlayerControls::n_buttons)
                continue;

            PlayerControls::GetButton(s_last_controls[Screens[m.screen].players[m.player]], m.message) = (m.type == XMessage::Type::press);
        }
    }

    int numPlayers_p = numPlayers;

    // fix a bug affecting main menu dead mode
    if(GameMenu || GameOutro)
        numPlayers_p = maxLocalPlayers;

    for(int A = 1; A <= numPlayers_p && A <= maxNetplayPlayers; A++)
        Player[A].Controls = s_last_controls[A];

    // check for legacy pause key
    if(g_hotkeysPressed[Hotkeys::Buttons::LegacyPause] != -1)
    {
        int A = g_hotkeysPressed[Hotkeys::Buttons::LegacyPause];

        if(A >= 1 && A <= numPlayers)
            Player[A].Controls.Start = true;
        else
            SharedControls.Pause = true;

        SharedControls.LegacyPause = true;
    }

#ifndef THEXTECH_NO_SDL_BUILD
    // never warp the system cursor if it was moved this frame
    if(SharedCursor.SDLCursorMove)
        SharedCursor.SDLCursorMove = false;
    else
#endif
    if(SharedCursor.Move)
    {
        if(SharedCursor.X >= 0. && SharedCursor.Y >= 0.)
        {
            int window_x, window_y;
            XRender::mapFromScreen(SharedCursor.X, SharedCursor.Y, &window_x, &window_y);
            XWindow::placeCursor(window_x, window_y);
        }
    }

    // sync controls
    Record::Sync();

    for(int i = 0; i < l_screen->player_count; i++)
        speedRun_syncControlKeys(i, Player[l_screen->players[i]].Controls);

    // resolve invalid states and override players without controls
    For(B, 1, numPlayers)
    {
        // erase for non-existant players during main menu and outro
        if((GameMenu || GameOutro) && B > (int)g_InputMethods.size())
            Player[B].Controls = blankControls;

        // override in ClonedPlayerMode and SingleCoop mode (slightly different from original case which checked if numPlayers != 2)
        if((g_ClonedPlayerMode || SingleCoop) && B > 1)
        {
            // new location for cloned player code ("superbdemo128", was misplaced in ClownCar previously)
            Player[B].Controls = Player[1].Controls;

            // allow pausing in SingleCoop
            if(SingleCoop)
                Player[B].UnStart |= Player[1].UnStart;

            continue;
        }

        auto& p = Player[B];
        Controls_t& c = p.Controls;

        if(!c.Start && !c.Jump)
            p.UnStart = true;

        if(c.Up && c.Down)
        {
            c.Up = false;
            c.Down = false;
        }

        if(c.Left && c.Right)
        {
            c.Left = false;
            c.Right = false;
        }

        // don't remap AltRun when player has Statue power
        if(!(p.State == 5 && p.Mount == 0) && c.AltRun)
            c.Run = true;

        if(ForcedControls && GamePaused == PauseCode::None)
            c = ForcedControl;
    }

    // single coop code -- may want to revise
    if(SingleCoop > 0)
    {
        if(numPlayers == 1 || g_ClonedPlayerMode)
            SingleCoop = 0;

        if(SingleCoop == 1)
            Player[2].Controls = blankControls;
        else
            Player[1].Controls = blankControls;
    }

    For(A, 1, numPlayers)
    {
        {
            Player_t& p = Player[A];

            if(p.SpinJump)
                p.Direction = (p.SpinFrame < 4 || p.SpinFrame > 9) ? -1 : 1;
        }
    }

    // indicate if some control slots are missing
    if(!prev_okay && !SingleCoop && !GameMenu && !LevelEditor && !Record::replay_file && check_lost_devices)
        okay = false;

    // trigger hotkeys
    for(size_t i = 0; i < Hotkeys::n_buttons; i++)
    {
        if(s_hotkeysPressedOld[i] != g_hotkeysPressed[i] && g_hotkeysPressed[i] != -1)
            Hotkeys::Activate(i, g_hotkeysPressed[i]);

        s_hotkeysPressedOld[i] = g_hotkeysPressed[i];
        g_hotkeysPressed[i] = -1;
    }

    if(s_requestedPause != PauseCode::None && GamePaused != s_requestedPause)
    {
        PauseCode p = s_requestedPause;
        s_requestedPause = PauseCode::None;

        if(p == PauseCode::TextEntry)
            cheats_setBuffer(TextEntryScreen::Run(g_gameStrings.pauseItemEnterCode));
        else
            PauseGame(p);

        MenuCursorCanMove = false;
        MenuMouseRelease = false;
        MouseRelease = false;
    }
    else if(s_requestedPause != PauseCode::None)
    {
        if(s_requestedPause == PauseCode::TextEntry)
            TextEntryScreen::Commit();

        s_requestedPause = PauseCode::None;
    }

    g_disallowHotkeys = false;

    return okay;
}

void SaveConfig(IniProcessing* ctl)
{
    for(InputMethodType* type : g_InputMethodTypes)
        type->SaveConfig(ctl);
}

void LoadConfig(IniProcessing* ctl)
{
    for(InputMethodType* type : g_InputMethodTypes)
    {
        type->ClearProfiles(g_InputMethods);
        type->LoadConfig(ctl);
    }
}

void SaveConfig()
{
    std::string controlsPath = AppPathManager::settingsControlsFileSTD();
    IniProcessing controls(controlsPath);
    SaveConfig(&controls);

#ifdef PGE_FILE_PROC_SUPPORT
    std::string outData;
    controls.writeIniMemory(outData);
    FileProc::addFileSave(std::move(outData), controlsPath);
#else
    controls.writeIniFile();
    AppPathManager::syncFs();
#endif

    pLogDebug("Saved control mappings: %s", controlsPath.c_str());
}

void LoadConfig()
{
    std::string configPath = AppPathManager::settingsFileSTD();
    std::string controlsPath = AppPathManager::settingsControlsFileSTD();

    // Keep backward compatibility and restore old mappings from the "thextech.ini"
    const std::string *load_path = Files::fileExists(controlsPath) ? &controlsPath :
        Files::fileExists(configPath) ? &configPath : nullptr;

    if(!load_path)
    {
        // make a new empty config file
        SaveConfig();
    }
    else
    {
        IniProcessing controls(*load_path);
        LoadConfig(&controls);
    }
}

InputMethod* PollInputMethod() noexcept
{
    // don't poll unless there is a free slot
    size_t player_no = 0;

    while(player_no < g_InputMethods.size() && g_InputMethods[player_no] != nullptr)
        player_no ++;

    if(player_no >= maxLocalPlayers)
        return nullptr;

    // try all input method types
    InputMethod* new_method = nullptr;

    for(InputMethodType* type : g_InputMethodTypes)
    {
        new_method = type->Poll(g_InputMethods);

        if(new_method)
            break;
    }

    if(!new_method)
        return nullptr;

    // check that the InputMethodType properly assigned itself as the new InputMethod's Type
    SDL_assert_release(new_method->Type != nullptr); // InputMethodType did not assign itself as Type for new InputMethod

    if(!new_method->Type)
        return nullptr;

    // tentatively add to the input method list so we can call SetInputMethodProfile
    if(player_no < g_InputMethods.size())
        g_InputMethods[player_no] = new_method;
    else
        g_InputMethods.push_back(new_method);

    // if a profile has already been assigned, activate any hooks possible
    if(new_method->Profile)
        SetInputMethodProfile((int)player_no, new_method->Profile);

    // try a number of ways of assigning a profile if one has not already been assigned
    std::vector<InputMethodProfile*> profiles = new_method->Type->GetProfiles();

    // fallback 1: last profile used by this player index
    if(!new_method->Profile)
    {
        InputMethodProfile* default_profile = new_method->Type->GetDefaultProfile((int)player_no);

        if(default_profile)
            SetInputMethodProfile((int)player_no, default_profile);
    }

    // fallback 2: find first unused profile
    if(!new_method->Profile)
    {
        size_t i;

        for(i = 0; i < profiles.size(); i++)
        {
            bool unused = true;

            for(InputMethod* other_method : g_InputMethods)
            {
                if(other_method && other_method->Profile == profiles[i])
                {
                    unused = false;
                    break;
                }
            }

            if(unused)
                break;
        }

        if(i != profiles.size())
            SetInputMethodProfile((int)player_no, profiles[i]);
    }

    // fallback 3: use first profile
    if(!new_method->Profile && !profiles.empty())
        SetInputMethodProfile((int)player_no, profiles[0]);

    // fallback 4: new default profile
    if(!new_method->Profile)
        SetInputMethodProfile((int)player_no, new_method->Type->AddProfile());

    // should only STILL be null if something is very wrong (alloc failed, etc)
    if(!new_method->Profile)
    {
        pLogWarning("Failed to find/alloc/set profile for new %s.",
                    new_method->Type->Name.c_str());
        delete new_method;
        return nullptr;
    }

    pLogDebug("Just activated new %s '%s' with profile '%s'.",
              new_method->Type->Name.c_str(),
              new_method->Name.c_str(),
              new_method->Profile->Name.c_str());

    return new_method;
}

void DeleteInputMethod(InputMethod* method)
{
    if(!method)
        return;

    std::vector<InputMethod*>::iterator loc = std::find(g_InputMethods.begin(), g_InputMethods.end(), method);

    while(loc != g_InputMethods.end())
    {
        *loc = nullptr;
        loc = std::find(g_InputMethods.begin(), g_InputMethods.end(), method);
    }

    pLogDebug("Just disconnected %s '%s' with profile '%s'.",
              method->Type->Name.c_str(),  method->Name.c_str(), method->Profile->Name.c_str());
    delete method;
}

void DeleteInputMethodSlot(int slot)
{
    if(slot < 0 || (size_t)slot > g_InputMethods.size())
        return;

    if(g_InputMethods[slot] != nullptr)
        DeleteInputMethod(g_InputMethods[slot]);

    g_InputMethods.erase(g_InputMethods.begin() + slot);
}

bool SetInputMethodProfile(int player_no, InputMethodProfile* profile)
{
    if(player_no >= (int)g_InputMethods.size() || !g_InputMethods[player_no] || !profile)
        return false;

    InputMethod* method = g_InputMethods[player_no];

    if(!method->Type)
        return false;

    return method->Type->SetProfile(method, player_no, profile, g_InputMethods);
}

bool SetInputMethodProfile(InputMethod* method, InputMethodProfile* profile)
{
    if(!method || !profile || !method->Type)
        return false;

    std::vector<InputMethod*>::iterator loc = std::find(g_InputMethods.begin(), g_InputMethods.end(), method);
    size_t player_no = loc - g_InputMethods.begin();

    if(player_no == g_InputMethods.size())
        return false;

    return method->Type->SetProfile(method, (int)player_no, profile, g_InputMethods);
}

void ClearInputMethods()
{
    for(size_t i = 0; i < g_InputMethods.size(); i++)
        DeleteInputMethod(g_InputMethods[i]);

    g_InputMethods.clear();
}

void RemoveNullInputMethods()
{
    // remove any null input methods
    for(size_t i = 0; i < Controls::g_InputMethods.size(); )
    {
        if(Controls::g_InputMethods[i])
            i++;
        else
            Controls::DeleteInputMethodSlot((int)i);
    }
}

MenuControls_t GetMenuControls(int limit_player)
{
    MenuControls_t ret;
    ret.Up = SharedControls.MenuUp;
    ret.Down = SharedControls.MenuDown;
    ret.Left = SharedControls.MenuLeft;
    ret.Right = SharedControls.MenuRight;
    ret.Home = SharedCursor.Tertiary;

    ret.Do = SharedControls.MenuDo || SharedControls.Pause;
    ret.Back = SharedControls.MenuBack;

    ret.Erase = false;

    for(size_t i = 0; l_screen && i < (size_t)l_screen->player_count; i++)
    {
        if(limit_player != 0 && l_screen->players[i] != limit_player)
            continue;

        const Controls_t &c = g_RawControls[i];

        // alt menu controls: Jump is back, AltJump is Do
        if(i < g_InputMethods.size() && g_InputMethods[i] && g_InputMethods[i]->Profile && g_InputMethods[i]->Profile->m_altMenuControls)
        {
            ret.Back |= c.Jump;
            ret.Do |= c.AltJump;
        }
        // normal menu controls: Jump is Do, AltJump is Back
        else
        {
            ret.Do |= c.Jump;
            ret.Back |= c.AltJump;
        }

        ret.Do |= c.Start;
        ret.Back |= c.Run;

        ret.Up |= c.Up;
        ret.Down |= c.Down;
        ret.Left |= c.Left;
        ret.Right |= c.Right;

        ret.Home |= c.Drop;
        ret.Erase |= c.AltRun;
    }

    return ret;
}


// player is 1-indexed :(
void Rumble(int player, int ms, float strength)
{
    if(GameMenu || GameOutro)
        return;

    const Screen_t& screen = ScreenByPlayer(player);

    if(&screen != l_screen)
        return;

    int l_player_i = 0;
    while(l_player_i < screen.player_count && player != screen.players[l_player_i])
        l_player_i++;

    if(l_player_i == screen.player_count)
        return;

    if(l_player_i >= (int)g_InputMethods.size())
        return;

    if(!g_InputMethods[l_player_i])
        return;

    if(!g_InputMethods[l_player_i]->Profile)
        return;

    if(!g_InputMethods[l_player_i]->Profile->m_rumbleEnabled)
        return;

    g_InputMethods[l_player_i]->Rumble(ms, strength);
}

void RumbleAllPlayers(int ms, float strength)
{
    if(GameMenu || GameOutro)
        return;

    for(InputMethod* method : g_InputMethods)
    {
        if(!method)
            continue;

        if(!method->Profile)
            continue;

        if(!method->Profile->m_rumbleEnabled)
            continue;

        method->Rumble(ms, strength);
    }
}


StatusInfo GetStatus(int l_player_i)
{
    // return something blank if player doesn't exist
    if(l_player_i < 0 || l_player_i >= (int)g_InputMethods.size() || g_InputMethods[l_player_i] == nullptr)
        return StatusInfo();

    // return something blank if l_player_i doesn't want to show status
    if(!g_InputMethods[l_player_i]->Profile || !g_InputMethods[l_player_i]->Profile->m_showPowerStatus)
        return StatusInfo();

    return g_InputMethods[l_player_i]->GetStatus();
}


#ifdef TOUCHSCREEN_H
SDL_FORCE_INLINE InputMethod_TouchScreen* s_getActiveTouchScreen(int *player_no_p = nullptr)
{
    // only want to render when the touchscreen is in use
    InputMethod_TouchScreen* ret = nullptr;

    if(player_no_p)
        *player_no_p = 1;

    for(size_t i = 0; i < g_InputMethods.size(); i++)
    {
        InputMethod* method = g_InputMethods[i];

        if(!method)
            continue;

        auto* m = dynamic_cast<InputMethod_TouchScreen*>(method);
        if(m)
        {
            ret = m;
            if(player_no_p)
                *player_no_p = (int)i + 1;
            break;
        }
    }

    return ret;
}

SDL_FORCE_INLINE InputMethodType_TouchScreen* s_getTouchScreenType()
{
    InputMethodType_TouchScreen* ret = nullptr;

    for(InputMethodType* type : g_InputMethodTypes)
    {
        if(!type)
            continue;

        auto* t = dynamic_cast<InputMethodType_TouchScreen*>(type);

        if(t)
        {
            ret = t;
            break;
        }
    }

    return ret;
}
#endif

void RenderTouchControls()
{
#ifdef TOUCHSCREEN_H
    // only want to render when the touchscreen is in use
    InputMethod_TouchScreen* active_touchscreen = nullptr;
    int player_no = 1;

    active_touchscreen = s_getActiveTouchScreen(&player_no);

    if(!g_renderTouchscreen)
        return;

    InputMethodType_TouchScreen* touchscreen = nullptr;

    if(active_touchscreen)
        touchscreen = dynamic_cast<InputMethodType_TouchScreen*>(active_touchscreen->Type);
    else
        touchscreen = s_getTouchScreenType();

    if(!touchscreen)
        return;

    touchscreen->m_controller.render(player_no);
#endif // #ifdef TOUCHSCREEN_H
}

void UpdateTouchScreenSize()
{
#ifdef TOUCHSCREEN_H
    InputMethodType_TouchScreen* touchscreen = s_getTouchScreenType();

    if(!touchscreen)
        return;

    touchscreen->m_controller.updateScreenSize();
#endif // #ifdef TOUCHSCREEN_H
}

void LoadTouchScreenGFX()
{
#ifdef TOUCHSCREEN_H
    InputMethodType_TouchScreen* touchscreen = s_getTouchScreenType();

    if(!touchscreen)
        return;

    touchscreen->m_controller.loadGFX();
#endif // #ifdef TOUCHSCREEN_H
}

} // namespace Controls


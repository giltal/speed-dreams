/***************************************************************************

    file        : profilemenu.cpp
    copyright   : (C) 2026 RPI5 Race Simulator

 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

/** @file
    The player profiles screens (see GfProfiles):
    - the profile list: the Guest and the profiles, the current one marked;
      choosing another one restarts the game as that profile;
    - a name entry screen (an on-screen keyboard for a game pad, the real
      keyboard works too), for a new profile and for renaming one;
    - a yes / no question (deleting a profile);
    - the records of the current profile: totals, the best lap on each
      track, the last races;
    - the profile's driver: nationality, skill level, gears, racing number, pit stops
      and its controls (drivermenu.xml).
    Their controls come from the templates of profilemenu.xml (the driver
    screen: drivermenu.xml).
*/

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include <tgfclient.h>

#include <profiles.h>
#include <drivers.h>
#include <robot.h>
#include <playerpref.h>
#include <controlconfig.h>

#include "profilemenu.h"


static const char* const MenuFile = "profilemenu.xml";

static const unsigned MaxProfiles = 8;

static void* PrevMenu = 0;


// Helpers -------------------------------------------------------------------

// A new screen with the background, the logo and the title.
static void* createScreen(void** phparm, const std::string& strTitle,
                          tfuiCallback onActivate = 0)
{
    void* hscr = GfuiScreenCreate(NULL, NULL, onActivate, NULL, (tfuiCallback)NULL, 1);
    *phparm = GfuiMenuLoad(MenuFile);
    GfuiMenuCreateStaticControls(hscr, *phparm);
    GfuiMenuCreateLabelControl(hscr, *phparm, "Title", true, strTitle.c_str());
    return hscr;
}

static int addButton(void* hscr, void* hparm, const char* pszTemplate,
                     const std::string& strText, int x, int y,
                     void* userData, tfuiCallback onPush, const char* pszTip = "")
{
    return GfuiMenuCreateTextButtonControl(hscr, hparm, pszTemplate, userData, onPush,
                                           NULL, (tfuiCallback)NULL, (tfuiCallback)NULL,
                                           true, strText.c_str(), pszTip, x, y);
}

static int addLabel(void* hscr, void* hparm, const char* pszTemplate,
                    const std::string& strText, int x, int y)
{
    return GfuiMenuCreateLabelControl(hscr, hparm, pszTemplate, true, strText.c_str(), x, y);
}

static void releaseScreen(void*& hscr)
{
    if (hscr)
        GfuiScreenRelease(hscr);
    hscr = 0;
}

// Restart the game as a profile (the Guest: "").
static void switchTo(const std::string& strId)
{
    const std::string strDir = strId.empty() ? std::string() : GfProfiles::dirOf(strId);
    GfLogInfo("Switching to profile '%s' (%s): restarting\n",
              strId.empty() ? GfProfiles::GuestName : strId.c_str(),
              strDir.empty() ? "default user settings" : strDir.c_str());

    GfProfiles::setLast(strId); // Start as it after a power cycle too.
    GfuiApp().setRestartOption("lc", "localdir", strDir);
    GfuiApp().restart();
}


// Yes / no question ---------------------------------------------------------

static void* ConfirmScr = 0;
static void* ConfirmPrev = 0;
static void (*ConfirmOnYes)() = 0;

static void onConfirmNo(void*)
{
    void* hPrev = ConfirmPrev;
    GfuiScreenActivate(hPrev);
    releaseScreen(ConfirmScr);
}

static void onConfirmYes(void*)
{
    void (*onYes)() = ConfirmOnYes;
    onConfirmNo(0);
    if (onYes)
        onYes();
}

static void confirm(void* prevScr, const std::string& strTitle,
                    const std::string& strQuestion, void (*onYes)())
{
    releaseScreen(ConfirmScr);
    ConfirmPrev = prevScr;
    ConfirmOnYes = onYes;

    void* hparm;
    ConfirmScr = createScreen(&hparm, strTitle);
    addLabel(ConfirmScr, hparm, "Text", strQuestion, 80, 280);
    addLabel(ConfirmScr, hparm, "Text", "This cannot be undone.", 80, 250);
    const int nNoId = addButton(ConfirmScr, hparm, "ActionButton", "No", 200, 180, NULL, onConfirmNo);
    addButton(ConfirmScr, hparm, "ActionButton", "Yes", 360, 180, NULL, onConfirmYes);
    GfParmReleaseHandle(hparm);

    GfuiMenuDefaultKeysAdd(ConfirmScr);
    GfuiAddKey(ConfirmScr, GFUIK_ESCAPE, "No", NULL, onConfirmNo, NULL);

    GfuiScreenActivate(ConfirmScr);
    GfuiFocusSet(ConfirmScr, nNoId); // No unless chosen otherwise
}


// Name entry (the on-screen keyboard) ----------------------------------------

static std::string NameRenameId; // "" : a new profile
static std::string NameError;

static std::string trimmed(const char* pszText)
{
    std::string str(pszText ? pszText : "");
    while (!str.empty() && str[str.size() - 1] == ' ')
        str.erase(str.size() - 1);
    while (!str.empty() && str[0] == ' ')
        str.erase(0, 1);
    return str;
}

// Refuse a name that is not usable (the keyboard shows why).
static const char* onNameCheck(const char* pszText, void*)
{
    const std::string strName = trimmed(pszText);
    NameError = GfProfiles::checkName(strName, NameRenameId);
    if (NameError.empty())
    {
        if (NameRenameId.empty())
        {
            const std::string strId = GfProfiles::create(strName);
            if (strId.empty())
                NameError = "Could not create the profile";
            else
                switchTo(strId); // Play as the new profile.
        }
        else if (!GfProfiles::rename(NameRenameId, strName))
            NameError = "Could not rename the profile";
        else
            switchTo(NameRenameId); // The new name everywhere.
    }
    return NameError.c_str();
}

static void enterName(const std::string& strRenameId)
{
    NameRenameId = strRenameId;
    GfuiTextEntry(strRenameId.empty() ? "New profile name" : "Rename profile",
                  strRenameId.empty() ? "" : GfProfiles::currentName().c_str(),
                  (int)GfProfiles::MaxNameLength, false, NULL, NULL, onNameCheck);
}


// Records -------------------------------------------------------------------

static const int NRecordRows = 10;

static void* RecordsScr = 0;
static void* RecordsPrev = 0;
static GfProfiles::Stats RecStats;
static bool RecShowHistory = false;
static int RecPage = 0;
static int RecHeaderIds[4];
static int RecCellIds[NRecordRows][4];
static int RecPageLabelId, RecViewButtonId, RecPrevButtonId, RecNextButtonId;

static int recordCount()
{
    return RecShowHistory ? (int)RecStats.vecHistory.size() : (int)RecStats.vecTracks.size();
}

static int pageCount()
{
    return std::max(1, (recordCount() + NRecordRows - 1) / NRecordRows);
}

static std::string positionText(int nPos, int nCars)
{
    if (nPos <= 0)
        return "DNF";
    std::ostringstream oss;
    oss << 'P' << nPos;
    if (nCars > 0)
        oss << " / " << nCars;
    return oss.str();
}

static void showRecords()
{
    static const char* const TrackHeaders[4] = { "Track", "Best lap", "Car", "Races / wins" };
    static const char* const HistoryHeaders[4] = { "Date, track", "Result", "Car", "Prize" };
    for (int c = 0; c < 4; c++)
        GfuiLabelSetText(RecordsScr, RecHeaderIds[c],
                         RecShowHistory ? HistoryHeaders[c] : TrackHeaders[c]);

    RecPage = std::max(0, std::min(RecPage, pageCount() - 1));
    for (int r = 0; r < NRecordRows; r++)
    {
        const int i = RecPage * NRecordRows + r;
        std::string astrCells[4];
        if (i < recordCount())
        {
            std::ostringstream oss[4];
            if (RecShowHistory)
            {
                const GfProfiles::HistoryEntry& h = RecStats.vecHistory[i];
                oss[0] << h.strDate << "  " << h.strTrackName;
                oss[1] << positionText(h.nPos, h.nCars);
                oss[2] << h.strCarName;
                if (h.nPrize > 0)
                    oss[3] << GfProfiles::formatMoney(h.nPrize);
            }
            else
            {
                const GfProfiles::TrackRecord& t = RecStats.vecTracks[i];
                oss[0] << t.strTrackName;
                oss[1] << GfProfiles::formatLapTime(t.dBestLap);
                oss[2] << t.strCarName;
                oss[3] << t.nRaces << " / " << t.nWins;
                if (t.nBestPos > 0)
                    oss[3] << "  (best P" << t.nBestPos << ')';
            }
            for (int c = 0; c < 4; c++)
                astrCells[c] = oss[c].str();
        }
        else if (i == 0)
        {
            astrCells[0] = RecShowHistory ? "No races yet" : "No laps yet";
        }
        for (int c = 0; c < 4; c++)
            GfuiLabelSetText(RecordsScr, RecCellIds[r][c], astrCells[c].c_str());
    }

    std::ostringstream ossPage;
    ossPage << (RecShowHistory ? "Last races" : "Track records")
            << "  -  page " << RecPage + 1 << " / " << pageCount();
    GfuiLabelSetText(RecordsScr, RecPageLabelId, ossPage.str().c_str());
    GfuiButtonSetText(RecordsScr, RecViewButtonId, RecShowHistory ? "Tracks" : "Last races");
    GfuiEnable(RecordsScr, RecPrevButtonId, RecPage > 0 ? GFUI_ENABLE : GFUI_DISABLE);
    GfuiEnable(RecordsScr, RecNextButtonId, RecPage + 1 < pageCount() ? GFUI_ENABLE : GFUI_DISABLE);
}

static void onRecordsView(void*)
{
    RecShowHistory = !RecShowHistory;
    RecPage = 0;
    showRecords();
}

static void onRecordsPrev(void*)
{
    RecPage--;
    showRecords();
}

static void onRecordsNext(void*)
{
    RecPage++;
    showRecords();
}

static void onRecordsBack(void*)
{
    void* hPrev = RecordsPrev;
    GfuiScreenActivate(hPrev);
    releaseScreen(RecordsScr);
}

static void showRecordsScreen(void* prevScr)
{
    releaseScreen(RecordsScr);
    RecordsPrev = prevScr;
    RecStats = GfProfiles::stats(GfProfiles::currentId());
    RecShowHistory = false;
    RecPage = 0;

    void* hparm;
    RecordsScr = createScreen(&hparm, "Records of " + RecStats.strName);

    std::ostringstream oss1, oss2;
    oss1 << "Winnings " << GfProfiles::formatMoney(RecStats.nWinnings)
         << "     Races " << RecStats.nRaces << "     Wins " << RecStats.nWins
         << "     Podiums " << RecStats.nPodiums;
    oss2.setf(std::ios::fixed);
    oss2.precision(1);
    oss2 << "Laps " << RecStats.nLaps << "     Distance " << RecStats.dDistance / 1000.0 << " km"
         << "     Sessions " << RecStats.nSessions;
    if (!RecStats.strCreated.empty())
        oss2 << "     Since " << RecStats.strCreated;
    addLabel(RecordsScr, hparm, "Text", oss1.str(), 40, 384);
    addLabel(RecordsScr, hparm, "Text", oss2.str(), 40, 362);
    RecPageLabelId = addLabel(RecordsScr, hparm, "Text", "", 40, 330);

    static const int ColX[4] = { 40, 290, 380, 520 };
    const int yHeader = 304, dy = 21;
    for (int c = 0; c < 4; c++)
        RecHeaderIds[c] = addLabel(RecordsScr, hparm, "Header", "", ColX[c], yHeader);
    for (int r = 0; r < NRecordRows; r++)
        for (int c = 0; c < 4; c++)
            RecCellIds[r][c] = addLabel(RecordsScr, hparm, "Cell", "", ColX[c], yHeader - (r + 1) * dy);

    const int nBackId = addButton(RecordsScr, hparm, "BottomButton", "Back", 60, 44, NULL, onRecordsBack);
    RecViewButtonId = addButton(RecordsScr, hparm, "BottomButton", "Last races", 200, 44, NULL, onRecordsView,
                                "Track records or the last races");
    RecPrevButtonId = addButton(RecordsScr, hparm, "BottomButton", "Previous", 340, 44, NULL, onRecordsPrev);
    RecNextButtonId = addButton(RecordsScr, hparm, "BottomButton", "Next", 480, 44, NULL, onRecordsNext);

    GfParmReleaseHandle(hparm);

    GfuiMenuDefaultKeysAdd(RecordsScr);
    GfuiAddKey(RecordsScr, GFUIK_ESCAPE, "Back", NULL, onRecordsBack, NULL);
    GfuiAddKey(RecordsScr, GFUIK_LEFT, "Previous page", NULL, onRecordsPrev, NULL);
    GfuiAddKey(RecordsScr, GFUIK_RIGHT, "Next page", NULL, onRecordsNext, NULL);

    GfuiScreenActivate(RecordsScr);
    GfuiFocusSet(RecordsScr, nBackId);
    showRecords();
}


// Driver --------------------------------------------------------------------

// The profile's own driver: human.xml index 1, named after the profile. One
// row per setting, the controls a button away; all saved on Back.

static const char* const DriverMenuFile = "drivermenu.xml";
static const unsigned DriverIndex = 1;

static void* DriverScr = 0;
static void* DriverPrev = 0;
static void* DrvHdle = 0;   // drivers/human/human.xml
static void* PrefHdle = 0;  // drivers/human/preferences.xml
static int NationComboId, NationFlagId;
static int SkillComboId, GearComboId, ReverseComboId, NumberComboId, PitsComboId;

// The nationalities of the upstream player screen (playerconfig.cpp), each
// with its flag in data/img/flags/4x3png/<lower case code>.png.
static const char* const Nations[] =
{
    "AC", "AD", "AE", "AF", "AG", "AI", "AL", "AM", "AO", "AQ", "AR", "AS", "AT", "AU", "AW",
    "AX", "AZ", "BA", "BB", "BD", "BE", "BF", "BG", "BH", "BI", "BJ", "BL", "BM", "BN", "BO",
    "BQ", "BR", "BS", "BT", "BV", "BW", "BY", "BZ", "CA", "CC", "CD", "CEFTA", "CF", "CG", "CH",
    "CI", "CK", "CL", "CM", "CN", "CO", "CP", "CR", "CU", "CV", "CW", "CX", "CY", "CZ", "DE",
    "DG", "DJ", "DK", "DM", "DO", "DZ", "EA", "EC", "EE", "EG", "EH", "ER", "ES", "ES-CT", "ES-GA",
    "ES-PV", "ET", "EU", "FI", "FJ", "FK", "FM", "FO", "FR", "GA", "GB", "GB-ENG", "GB-NIR", "GB-SCT",
    "GB-WLS", "GD", "GE", "GF", "GG", "GH", "GI", "GL", "GM", "GN", "GP", "GQ", "GR", "GS", "GT",
    "GU", "GW", "GY", "HK", "HM", "HN", "HR", "HT", "HU", "IC", "ID", "IE", "IL", "IM", "IN",
    "IO", "IQ", "IR", "IS", "IT", "JE", "JM", "JO", "JP", "KE", "KG", "KH", "KI", "KM", "KN",
    "KP", "KR", "KW", "KY", "KZ", "LA", "LB", "LC", "LI", "LK", "LR", "LS", "LT", "LU", "LV",
    "LY", "MA", "MC", "MD", "ME", "MF", "MG", "MH", "MK", "ML", "MM", "MN", "MO", "MP", "MQ",
    "MR", "MS", "MT", "MU", "MV", "MW", "MX", "MY", "MZ", "NA", "NC", "NE", "NF", "NG", "NI",
    "NL", "NO", "NP", "NR", "NU", "NZ", "OM", "PA", "PE", "PF", "PG", "PH", "PK", "PL", "PM",
    "PN", "PR", "PS", "PT", "PW", "PY", "QA", "RE", "RO", "RS", "RU", "RW", "SA", "SB", "SC",
    "SD", "SE", "SG", "SH", "SI", "SJ", "SK", "SL", "SM", "SN", "SO", "SR", "SS", "ST", "SV",
    "SX", "SY", "SZ", "TA", "TC", "TD", "TF", "TG", "TH", "TJ", "TK", "TL", "TM", "TO",
    "TR", "TT", "TV", "TW", "TZ", "UA", "UG", "UM", "UN", "US", "UY", "UZ", "VA", "VC", "VE",
    "VG", "VI", "VN", "VU", "WF", "WS", "WW", "XK", "XX", "YE", "YT", "ZA", "ZM", "ZW"
};
static const int NNations = sizeof(Nations) / sizeof(Nations[0]);
static const char* const DefaultNation = "FR"; // as playerconfig.cpp

static const char* SkillValues[] = ROB_VALS_LEVEL;
static const char* const SkillNames[] =
    { "Arcade", "Semi-rookie", "Rookie", "Amateur", "Semi-pro", "Pro" };
static const int NSkills = sizeof(SkillNames) / sizeof(SkillNames[0]);

static const tGearChangeMode GearModes[] =
    { GEAR_MODE_AUTO, GEAR_MODE_SEQ, GEAR_MODE_GRID, GEAR_MODE_HBOX };
static const char* const GearValues[] = { HM_VAL_AUTO, HM_VAL_SEQ, HM_VAL_GRID, HM_VAL_HBOX };
static const char* const GearNames[] =
    { "Automatic", "Sequential (paddles)", "Grid (button per gear)", "H shifter" };
static const int NGears = sizeof(GearNames) / sizeof(GearNames[0]);

static const int MaxRaceNumber = 99;
static const int MaxPitStops = 5;

static std::string driverPath()
{
    std::ostringstream oss;
    oss << ROB_SECT_ROBOTS << '/' << ROB_LIST_INDEX << '/' << DriverIndex;
    return oss.str();
}

static std::string prefPath()
{
    std::ostringstream oss;
    oss << HM_SECT_PREF << '/' << HM_LIST_DRV << '/' << DriverIndex;
    return oss.str();
}

static int comboIndex(int nId)
{
    return (int)GfuiComboboxGetPosition(DriverScr, nId);
}

static void fillCombo(int nId, const std::vector<std::string>& vecChoices, int nSel)
{
    GfuiComboboxClear(DriverScr, nId);
    for (size_t i = 0; i < vecChoices.size(); i++)
        GfuiComboboxAddText(DriverScr, nId, vecChoices[i].c_str());
    GfuiComboboxSetSelectedIndex(DriverScr, nId,
                                 (unsigned)std::max(0, std::min((int)vecChoices.size() - 1, nSel)));
}

static tGearChangeMode selectedGearMode()
{
    const int i = comboIndex(GearComboId);
    return GearModes[std::max(0, std::min(NGears - 1, i))];
}

// Auto reverse only means something with automatic gears.
static void onGearChange(tComboBoxInfo*)
{
    GfuiEnable(DriverScr, ReverseComboId,
               selectedGearMode() == GEAR_MODE_AUTO ? GFUI_ENABLE : GFUI_DISABLE);
}

static int selectedNation()
{
    return std::max(0, std::min(NNations - 1, comboIndex(NationComboId)));
}

// The flag of the chosen nationality.
static void onNationChange(tComboBoxInfo*)
{
    std::string strFlag = Nations[selectedNation()];
    for (size_t i = 0; i < strFlag.size(); i++)
        strFlag[i] = (char)tolower((unsigned char)strFlag[i]);
    strFlag = "data/img/flags/4x3png/" + strFlag + ".png";
    if (!GfFileExists((std::string(GfDataDir()) + strFlag).c_str()))
        strFlag = "data/img/flags/4x3png/xx.png";
    GfuiStaticImageSet(DriverScr, NationFlagId, strFlag.c_str());
}

static void closeDriver()
{
    if (DrvHdle)
        GfParmReleaseHandle(DrvHdle);
    if (PrefHdle)
        GfParmReleaseHandle(PrefHdle);
    DrvHdle = PrefHdle = 0;

    void* hPrev = DriverPrev;
    GfuiScreenActivate(hPrev);
    releaseScreen(DriverScr);
}

static void saveDriver()
{
    const std::string strDrv = driverPath(), strPref = prefPath();
    const tGearChangeMode eGear = selectedGearMode();
    const int nGear = std::max(0, std::min(NGears - 1, comboIndex(GearComboId)));

    GfParmSetStr(DrvHdle, strDrv.c_str(), ROB_ATTR_NATION, Nations[selectedNation()]);
    GfParmSetStr(DrvHdle, strDrv.c_str(), ROB_ATTR_LEVEL,
                 SkillValues[std::max(0, std::min(NSkills - 1, comboIndex(SkillComboId)))]);
    GfParmSetNum(DrvHdle, strDrv.c_str(), ROB_ATTR_RACENUM, (char*)NULL,
                 (tdble)(comboIndex(NumberComboId) + 1));

    GfParmSetStr(PrefHdle, strPref.c_str(), HM_ATT_TRANS, GearValues[nGear]);
    GfParmSetNum(PrefHdle, strPref.c_str(), HM_ATT_NBPITS, (char*)NULL,
                 (tdble)comboIndex(PitsComboId));
    GfParmSetStr(PrefHdle, strPref.c_str(), HM_ATT_AUTOREVERSE,
                 comboIndex(ReverseComboId) == 0 ? HM_VAL_YES : HM_VAL_NO);

    // As the upstream player screen does (playerconfig.cpp PutPlayerSettings):
    // neutral / reverse reachable by shifting when no button is set for them.
    const bool bNoNeutral = !strcmp(GfParmGetStr(PrefHdle, strPref.c_str(), HM_ATT_GEAR_N, "-"), "-");
    const bool bNoReverse = !strcmp(GfParmGetStr(PrefHdle, strPref.c_str(), HM_ATT_GEAR_R, "-"), "-");
    GfParmSetStr(PrefHdle, strPref.c_str(), HM_ATT_SEQSHFT_ALLOW_NEUTRAL,
                 eGear == GEAR_MODE_SEQ && bNoNeutral ? HM_VAL_YES : HM_VAL_NO);
    GfParmSetStr(PrefHdle, strPref.c_str(), HM_ATT_SEQSHFT_ALLOW_REVERSE,
                 eGear == GEAR_MODE_SEQ && bNoReverse ? HM_VAL_YES : HM_VAL_NO);
    GfParmSetStr(PrefHdle, strPref.c_str(), HM_ATT_REL_BUT_NEUTRAL,
                 eGear == GEAR_MODE_GRID && bNoNeutral ? HM_VAL_YES : HM_VAL_NO);

    GfParmWriteFile(NULL, DrvHdle, "human");
    GfParmWriteFile(NULL, PrefHdle, "preferences");

    GfDrivers::self()->reload();
}

static void onDriverBack(void*)
{
    saveDriver();
    closeDriver();
}

static void onDriverControls(void*)
{
    // The controls screen edits PrefHdle; it is written with the rest on Back.
    GfuiScreenActivate(ControlMenuInit(DriverScr, PrefHdle, DriverIndex, selectedGearMode(), 0));
}

static void showDriverScreen(void* prevScr)
{
    releaseScreen(DriverScr);
    DriverPrev = prevScr;

    DrvHdle = GfParmReadFileLocal(HM_DRV_FILE, GFPARM_RMODE_REREAD | GFPARM_RMODE_CREAT);
    PrefHdle = GfParmReadFileLocal(HM_PREF_FILE, GFPARM_RMODE_REREAD | GFPARM_RMODE_CREAT);
    if (!DrvHdle || !PrefHdle)
    {
        GfLogError("Driver screen: cannot read %s / %s\n", HM_DRV_FILE, HM_PREF_FILE);
        if (DrvHdle)
            GfParmReleaseHandle(DrvHdle);
        if (PrefHdle)
            GfParmReleaseHandle(PrefHdle);
        DrvHdle = PrefHdle = 0;
        return;
    }

    const std::string strDrv = driverPath(), strPref = prefPath();

    DriverScr = GfuiScreenCreate(NULL, NULL, NULL, NULL, (tfuiCallback)NULL, 1);
    void* hparm = GfuiMenuLoad(DriverMenuFile);
    GfuiMenuCreateStaticControls(DriverScr, hparm);

    NationComboId = GfuiMenuCreateComboboxControl(DriverScr, hparm, "NationCombo", NULL, onNationChange);
    NationFlagId = GfuiMenuCreateStaticImageControl(DriverScr, hparm, "NationFlag");
    SkillComboId = GfuiMenuCreateComboboxControl(DriverScr, hparm, "SkillCombo", NULL, NULL);
    GearComboId = GfuiMenuCreateComboboxControl(DriverScr, hparm, "GearCombo", NULL, onGearChange);
    ReverseComboId = GfuiMenuCreateComboboxControl(DriverScr, hparm, "ReverseCombo", NULL, NULL);
    NumberComboId = GfuiMenuCreateComboboxControl(DriverScr, hparm, "NumberCombo", NULL, NULL);
    PitsComboId = GfuiMenuCreateComboboxControl(DriverScr, hparm, "PitsCombo", NULL, NULL);
    const int nControlsId =
        GfuiMenuCreateButtonControl(DriverScr, hparm, "ControlsButton", NULL, onDriverControls);
    const int nNameId = GfuiMenuCreateLabelControl(DriverScr, hparm, "NameLabel");
    const int nInfoId = GfuiMenuCreateLabelControl(DriverScr, hparm, "InfoLabel");
    GfuiMenuCreateButtonControl(DriverScr, hparm, "BackButton", NULL, onDriverBack);
    GfParmReleaseHandle(hparm);

    // Nationality.
    const std::string strNation = GfParmGetStr(DrvHdle, strDrv.c_str(), ROB_ATTR_NATION, DefaultNation);
    int nNation = 0;
    for (int i = 0; i < NNations; i++)
        if (!strcmp(Nations[i], DefaultNation))
            nNation = i;
    for (int i = 0; i < NNations; i++)
        if (strNation == Nations[i])
            nNation = i;
    fillCombo(NationComboId, std::vector<std::string>(Nations, Nations + NNations), nNation);
    onNationChange(0);

    // Skill level.
    const std::string strSkill = GfParmGetStr(DrvHdle, strDrv.c_str(), ROB_ATTR_LEVEL, SkillValues[2]);
    int nSkill = 2;
    for (int i = 0; i < NSkills; i++)
        if (strSkill == SkillValues[i])
            nSkill = i;
    fillCombo(SkillComboId, std::vector<std::string>(SkillNames, SkillNames + NSkills), nSkill);

    // Gear change.
    const std::string strGear = GfParmGetStr(PrefHdle, strPref.c_str(), HM_ATT_TRANS, HM_VAL_AUTO);
    int nGear = 0;
    for (int i = 0; i < NGears; i++)
        if (strGear == GearValues[i])
            nGear = i;
    fillCombo(GearComboId, std::vector<std::string>(GearNames, GearNames + NGears), nGear);

    // Auto reverse.
    std::vector<std::string> vecYesNo;
    vecYesNo.push_back("Yes");
    vecYesNo.push_back("No");
    const bool bReverse =
        strcmp(GfParmGetStr(PrefHdle, strPref.c_str(), HM_ATT_AUTOREVERSE, HM_VAL_YES), HM_VAL_NO) != 0;
    fillCombo(ReverseComboId, vecYesNo, bReverse ? 0 : 1);

    // Racing number.
    std::vector<std::string> vecNumbers;
    for (int i = 1; i <= MaxRaceNumber; i++)
        vecNumbers.push_back(std::to_string(i));
    const int nNumber = (int)GfParmGetNum(DrvHdle, strDrv.c_str(), ROB_ATTR_RACENUM, (char*)NULL, 1);
    fillCombo(NumberComboId, vecNumbers, nNumber - 1);

    // Pit stops.
    std::vector<std::string> vecPits;
    for (int i = 0; i <= MaxPitStops; i++)
        vecPits.push_back(i == 0 ? std::string("None") : std::to_string(i));
    const int nPits = (int)GfParmGetNum(PrefHdle, strPref.c_str(), HM_ATT_NBPITS, (char*)NULL, 0);
    fillCombo(PitsComboId, vecPits, nPits);

    onGearChange(0);

    const std::string strName = GfParmGetStr(DrvHdle, strDrv.c_str(), ROB_ATTR_NAME,
                                             GfProfiles::currentName().c_str());
    GfuiLabelSetText(DriverScr, nNameId, ("Driver: " + strName).c_str());
    GfuiLabelSetText(DriverScr, nInfoId, GfProfiles::isGuest()
                     ? "Create a profile to have a driver of your own."
                     : "The driver has the profile's name: rename it on the Profile screen.");

    GfuiMenuDefaultKeysAdd(DriverScr);
    GfuiAddKey(DriverScr, GFUIK_ESCAPE, "Save and go back", NULL, onDriverBack, NULL);

    GfuiScreenActivate(DriverScr);
    GfuiFocusSet(DriverScr, nControlsId);
}


// Profile list --------------------------------------------------------------

static void* ListScr = 0;
static std::vector<GfProfiles::Profile> VecProfiles;

static void onChoose(void* pIndex)
{
    const size_t i = (size_t)(long)pIndex;
    if (i >= VecProfiles.size() || VecProfiles[i].strId == GfProfiles::currentId())
        return;

    switchTo(VecProfiles[i].strId);
}

static void onNew(void*)
{
    enterName("");
}

static void onRename(void*)
{
    if (!GfProfiles::isGuest())
        enterName(GfProfiles::currentId());
}

static void deleteCurrent()
{
    if (GfProfiles::remove(GfProfiles::currentId()))
        switchTo(""); // Back to the Guest.
}

static void onDeleteProfile(void*)
{
    if (GfProfiles::isGuest())
        return;

    confirm(ListScr, "Delete profile",
            "Delete " + GfProfiles::currentName() + " and all the records?", deleteCurrent);
}

static void onRecords(void*)
{
    if (!GfProfiles::isGuest())
        showRecordsScreen(ListScr);
}

static void onDriver(void*)
{
    showDriverScreen(ListScr);
}

static void onListBack(void*)
{
    GfuiScreenActivate(PrevMenu);
}

static void createList()
{
    releaseScreen(ListScr);
    VecProfiles = GfProfiles::list();
    const std::string strCurrentId = GfProfiles::currentId();
    const bool bGuest = GfProfiles::isGuest();

    void* hparm;
    ListScr = createScreen(&hparm, "Profiles");

    // The profiles (the Guest first).
    int nCurrentButtonId = -1;
    for (size_t i = 0; i < VecProfiles.size() && i <= MaxProfiles; i++)
    {
        const bool bCurrent = VecProfiles[i].strId == strCurrentId;
        const int nId = addButton(ListScr, hparm, "ProfileButton",
                                  VecProfiles[i].strName + (bCurrent ? "  <" : ""),
                                  70, 370 - (int)i * 32, (void*)(long)i, onChoose,
                                  bCurrent ? "The current profile" : "Play as this profile (restarts the game)");
        if (bCurrent)
            nCurrentButtonId = nId;
    }

    // The current one.
    std::vector<std::string> vecInfo;
    vecInfo.push_back("Playing as " + GfProfiles::currentName());
    if (bGuest)
    {
        vecInfo.push_back("The Guest keeps no records.");
        vecInfo.push_back("Create a profile to keep your");
        vecInfo.push_back("best laps, results and winnings.");
    }
    else
    {
        const GfProfiles::Stats stats = GfProfiles::stats(strCurrentId);
        std::ostringstream oss1, oss2;
        oss1 << "Winnings " << GfProfiles::formatMoney(stats.nWinnings);
        oss2 << "Races " << stats.nRaces << "   Wins " << stats.nWins
             << "   Podiums " << stats.nPodiums;
        vecInfo.push_back(oss1.str());
        vecInfo.push_back(oss2.str());
    }
    for (size_t i = 0; i < vecInfo.size(); i++)
        addLabel(ListScr, hparm, i == 0 ? "InfoTitle" : "Text", vecInfo[i], 360, 376 - (int)i * 24);

    // What to do.
    const int x = 380, y0 = 250, dy = 34;
    const int nNewId = addButton(ListScr, hparm, "ActionButton", "New profile", x, y0, NULL, onNew,
                                 "Create a profile and play as it (restarts the game)");
    const int nRenameId = addButton(ListScr, hparm, "ActionButton", "Rename", x, y0 - dy, NULL, onRename,
                                    "Rename the current profile");
    const int nDeleteId = addButton(ListScr, hparm, "ActionButton", "Delete", x, y0 - 2 * dy, NULL, onDeleteProfile,
                                    "Delete the current profile and its records");
    const int nRecordsId = addButton(ListScr, hparm, "ActionButton", "Records", x, y0 - 3 * dy, NULL, onRecords,
                                     "Best laps, results and winnings");
    addButton(ListScr, hparm, "ActionButton", "Driver & controls", x, y0 - 4 * dy, NULL, onDriver,
              "The driver and the controls of this profile");

    addButton(ListScr, hparm, "BottomButton", "Back", 60, 44, NULL, onListBack);

    GfParmReleaseHandle(hparm);

    GfuiEnable(ListScr, nNewId, VecProfiles.size() <= MaxProfiles ? GFUI_ENABLE : GFUI_DISABLE);
    GfuiEnable(ListScr, nRenameId, bGuest ? GFUI_DISABLE : GFUI_ENABLE);
    GfuiEnable(ListScr, nDeleteId, bGuest ? GFUI_DISABLE : GFUI_ENABLE);
    GfuiEnable(ListScr, nRecordsId, bGuest ? GFUI_DISABLE : GFUI_ENABLE);

    GfuiMenuDefaultKeysAdd(ListScr);
    GfuiAddKey(ListScr, GFUIK_ESCAPE, "Back", NULL, onListBack, NULL);

    GfuiScreenActivate(ListScr);
    if (nCurrentButtonId >= 0)
        GfuiFocusSet(ListScr, nCurrentButtonId);
}

void ProfileMenuRun(void* prevMenu)
{
    PrevMenu = prevMenu;
    createList();
}

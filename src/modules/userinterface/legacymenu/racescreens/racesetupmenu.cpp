/***************************************************************************

    file        : racesetupmenu.cpp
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
    The one-screen race menu: the race mode, the track, the car and the race
    options on one screen, each a row that left / right change (a game pad's
    D-pad), then Start. No trip through separate track / drivers / options
    screens.

    It drives the same race data as the old screens (GfRace and its race
    manager, saved to config/raceman/<mode>.xml), for the Practice and the
    Quick Race modes. The other modes (championships, single events, online)
    are one button away, with their own set-up screens.

    A pad's X customizes the highlighted row: on the car rows the car's
    set-up for this track, on the others the race options screen (laps,
    distance, duration, time of day, clouds, rain).

    The Quick Race grid: the player's car plus the number of AI opponents
    chosen, all driving cars of the player's car class; and where the player
    starts. The screen's own choices (mode, opponents, grid) are kept in
    config/raceman/extra/racesetup.xml in the user settings (so per profile).
*/

#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

#include <tgfclient.h>

#include <raceman.h>
#include <robot.h>
#include <graphic.h>

#include <racemanagers.h>
#include <race.h>
#include <tracks.h>
#include <cars.h>
#include <drivers.h>
#include <profiles.h>

#include "legacymenu.h"
#include "racescreens.h"
#include "garagemenu.h"
#include "carsetupmenu.h"


// The race modes of this screen (race manager ids), as shown.
static const char* const ModeIds[] = { "quickrace", "practice" };
static const char* const ModeNames[] = { "Quick Race", "Practice" };
static const int NModes = sizeof(ModeIds) / sizeof(ModeIds[0]);

static const int LapChoices[] = { 1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 50 };
static const int NLapChoices = sizeof(LapChoices) / sizeof(LapChoices[0]);

enum EGridPos { eGridBack, eGridMiddle, eGridFront, eGridRandom, NGridPos };
static const char* const GridNames[NGridPos] =
    { "Back of the grid", "Middle of the grid", "Pole position", "Random" };

static const int MaxOpponents = 19;
static const int DefaultOpponents = 5;

static const char* const TimeOfDayValues[GfRace::nTimeSpecNumber] = RM_VALS_TIME;
static const char* const RainValues[GfRace::nRainSpecNumber] = RM_VALS_RAIN;

static const char* const SettingsFile = "config/raceman/extra/racesetup.xml";

// The screen.
static void* ScrHandle = 0;
static void* MainMenuHandle = 0;

static int ModeComboId, TrackCatComboId, TrackComboId, CarCatComboId, CarComboId;
static int LapsComboId, OpponentsComboId, SkillComboId, GridComboId, TimeComboId, RainComboId;
static int TrackOutlineImageId, TrackInfoLabelId, CarPreviewImageId, CarInfoLabelId;
static int StatusLabelId, StartButtonId, GarageButtonId, CarSetupButtonId;

// What the rows show (the ids / pointers behind the combo-box choices).
static std::vector<std::string> VecTrackCatIds;
static std::vector<GfTrack*> VecTracks;
static std::vector<std::string> VecCarCatIds;
static std::vector<GfCar*> VecCars;
static std::vector<int> VecTimeOfDay; // GfRace::ETimeOfDaySpec values shown
static int NMaxOpponents = 0;

// The screen's own settings.
static std::string ModeId = ModeIds[0];
static int NOpponents = DefaultOpponents;
static int GridPos = eGridBack;

static RmGarageMenu* PGarageMenu = 0;
static CarSetupMenu* PCarSetupMenu = 0;


static std::string capitalized(const char* psz)
{
    std::string str(psz ? psz : "");
    if (!str.empty())
        str[0] = (char)toupper((unsigned char)str[0]);
    return str;
}

static void loadSettings()
{
    void* hparm = GfParmReadFileLocal(SettingsFile, GFPARM_RMODE_REREAD | GFPARM_RMODE_CREAT);
    ModeId = GfParmGetStr(hparm, "Race Setup", "mode", ModeIds[0]);
    NOpponents = (int)GfParmGetNum(hparm, "Race Setup", "opponents", 0, DefaultOpponents);
    GridPos = (int)GfParmGetNum(hparm, "Race Setup", "grid", 0, eGridBack);
    GfParmReleaseHandle(hparm);

    if (!RmRaceSetupHandles(ModeId))
        ModeId = ModeIds[0];
    NOpponents = std::max(0, std::min(MaxOpponents, NOpponents));
    if (GridPos < 0 || GridPos >= NGridPos)
        GridPos = eGridBack;
}

static void saveSettings()
{
    void* hparm = GfParmReadFileLocal(SettingsFile, GFPARM_RMODE_REREAD | GFPARM_RMODE_CREAT);
    GfParmSetStr(hparm, "Race Setup", "mode", ModeId.c_str());
    GfParmSetNum(hparm, "Race Setup", "opponents", 0, (tdble)NOpponents);
    GfParmSetNum(hparm, "Race Setup", "grid", 0, (tdble)GridPos);
    GfParmWriteFile(NULL, hparm, "Race Setup");
    GfParmReleaseHandle(hparm);
}

static GfRace* race()
{
    return LmRaceEngine().race();
}

static bool isPractice()
{
    return race()->getManager() && race()->getManager()->getId() == "practice";
}

// The race session the options are for (the mode's only session).
static GfRace::Parameters* sessionParams()
{
    const GfRaceManager* pRaceMan = race()->getManager();
    if (!pRaceMan || pRaceMan->getSessionCount() == 0)
        return 0;
    GfRace::Parameters* pParams = race()->getParameters(pRaceMan->getSessionName(0));
    if (!pParams)
        pParams = race()->getParameters(RM_VAL_ANYRACE);
    return pParams;
}

// The player: the profile's driver (human.xml index 1), or the first human.
static GfDriver* player()
{
    GfDriver* pPlayer = GfDrivers::self()->getDriver("human", 1);
    if (pPlayer)
        return pPlayer;

    const std::vector<GfDriver*> vecHumans =
        GfDrivers::self()->getDriversWithTypeAndCategory(GfDriver::getType("human"));
    for (size_t i = 0; i < vecHumans.size(); i++)
        if (vecHumans[i]->isHuman() && !vecHumans[i]->isNetwork())
            return vecHumans[i];

    return 0;
}

// Save the race to its race manager file (what Start would save), so that
// each mode keeps its track, car and options.
static void storeRace()
{
    GfRace* pRace = race();
    if (!pRace->getManager() || !pRace->isDirty())
        return;

    pRace->store();
    GfParmWriteFile(NULL, pRace->getManager()->getDescriptorHandle(),
                    pRace->getManager()->getName().c_str());
}

// The AI drivers who can race the player's car class here.
static std::vector<GfDriver*> opponentsFor(const std::string& strCarCatId)
{
    std::vector<GfDriver*> vecOpponents;
    const std::vector<GfDriver*> vecDrivers =
        GfDrivers::self()->getDriversWithTypeAndCategory("", strCarCatId);
    for (size_t i = 0; i < vecDrivers.size(); i++)
    {
        GfDriver* pDriver = vecDrivers[i];
        if (!pDriver->isHuman() && !pDriver->isNetwork()
            && race()->acceptsDriverType(pDriver->getType()))
            vecOpponents.push_back(pDriver);
    }
    return vecOpponents;
}

// Rebuild the starting grid: the player with pCar (0: keep the car), and in a
// Quick Race the AI opponents (the ones already in the grid first, if they
// still fit), the player where chosen.
static void setupGrid(const GfCar* pCar)
{
    GfRace* pRace = race();
    GfDriver* pPlayer = player();
    if (!pPlayer)
    {
        GfLogError("Race menu: no human driver to race\n");
        return;
    }

    if (pCar)
        pPlayer->setCar(pCar);

    // A car of a class the race accepts.
    if (!pPlayer->getCar() || !pRace->acceptsCarCategory(pPlayer->getCar()->getCategoryId()))
    {
        const std::vector<std::string>& vecCatIds = GfCars::self()->getCategoryIds();
        for (size_t i = 0; i < vecCatIds.size(); i++)
        {
            if (!pRace->acceptsCarCategory(vecCatIds[i]))
                continue;
            const std::vector<GfCar*> vecCars = GfCars::self()->getCarsInCategory(vecCatIds[i]);
            if (!vecCars.empty())
            {
                pPlayer->setCar(vecCars[0]);
                break;
            }
        }
    }

    std::vector<GfDriver*> vecOpponents;
    NMaxOpponents = 0;
    if (!isPractice() && pPlayer->getCar())
    {
        std::vector<GfDriver*> vecCandidates = opponentsFor(pPlayer->getCar()->getCategoryId());
        NMaxOpponents = std::min((int)vecCandidates.size(), MaxOpponents);
        const int nWanted = std::min(NOpponents, NMaxOpponents);

        // Keep the ones already in the grid.
        const std::vector<GfDriver*> vecPrevious = pRace->getCompetitors();
        for (size_t i = 0; i < vecPrevious.size() && (int)vecOpponents.size() < nWanted; i++)
        {
            std::vector<GfDriver*>::iterator it =
                std::find(vecCandidates.begin(), vecCandidates.end(), vecPrevious[i]);
            if (it != vecCandidates.end())
            {
                vecOpponents.push_back(*it);
                vecCandidates.erase(it);
            }
        }

        // And others at random.
        for (int i = (int)vecCandidates.size() - 1; i > 0; i--)
            std::swap(vecCandidates[i], vecCandidates[rand() % (i + 1)]);
        for (size_t i = 0; i < vecCandidates.size() && (int)vecOpponents.size() < nWanted; i++)
            vecOpponents.push_back(vecCandidates[i]);
    }

    // The grid, the player where chosen.
    std::vector<GfDriver*> vecGrid(vecOpponents);
    size_t nPlayerPos = vecGrid.size();
    switch (GridPos)
    {
        case eGridMiddle: nPlayerPos = vecGrid.size() / 2; break;
        case eGridFront: nPlayerPos = 0; break;
        case eGridRandom: nPlayerPos = rand() % (vecGrid.size() + 1); break;
        default: break;
    }
    vecGrid.insert(vecGrid.begin() + nPlayerPos, pPlayer);

    pRace->removeAllCompetitors();
    for (size_t i = 0; i < vecGrid.size(); i++)
        pRace->appendCompetitor(vecGrid[i]);
    pRace->setFocusedCompetitor(pPlayer);
    pRace->setDirty();
}

// Is a race option configurable (the mode's options, the graphics, the cars)?
static bool optionAvailable(unsigned bfOption)
{
    GfRace::Parameters* pParams = sessionParams();
    if (!pParams || !(pParams->bfOptions & bfOption))
        return false;

    if (bfOption == RM_CONF_TIME_OF_DAY)
    {
        void* hparm = GfParmReadFileLocal(GR_PARAM_FILE, GFPARM_RMODE_STD);
        const bool bSkyDome =
            (int)GfParmGetNum(hparm, GR_SCT_GRAPHIC, GR_ATT_SKYDOMEDISTANCE, NULL, 0) != 0;
        GfParmReleaseHandle(hparm);
        return bSkyDome;
    }

    if (bfOption == RM_CONF_RAIN_FALL)
        return (race()->getSupportedFeatures() & RM_FEATURE_WETTRACK) != 0;

    return true;
}

static void setCombo(int nId, const std::vector<std::string>& vecChoices, int nSel, bool bEnabled)
{
    GfuiComboboxClear(ScrHandle, nId);
    for (size_t i = 0; i < vecChoices.size(); i++)
        GfuiComboboxAddText(ScrHandle, nId, vecChoices[i].c_str());
    if (!vecChoices.empty())
        GfuiComboboxSetSelectedIndex(ScrHandle, nId,
                                     (unsigned)std::max(0, std::min((int)vecChoices.size() - 1, nSel)));
    GfuiEnable(ScrHandle, nId, bEnabled && vecChoices.size() > 1 ? GFUI_ENABLE : GFUI_DISABLE);
}

static void setCarPreview(const GfDriver* pPlayer)
{
    std::string strFile = pPlayer->getSkin().getCarPreviewFileName();
    if (strFile.empty())
    {
        const std::vector<GfDriverSkin> vecSkins = pPlayer->getPossibleSkins(pPlayer->getCar()->getId());
        if (!vecSkins.empty())
            strFile = vecSkins[0].getCarPreviewFileName();
    }

    const std::string strLocal = std::string(GfLocalDir()) + strFile;
    if (!strFile.empty() && GfFileExists(strLocal.c_str()))
        GfuiStaticImageSet(ScrHandle, CarPreviewImageId, strLocal.c_str());
    else if (!strFile.empty() && GfFileExists(strFile.c_str()))
        GfuiStaticImageSet(ScrHandle, CarPreviewImageId, strFile.c_str());
    else
        GfuiStaticImageSet(ScrHandle, CarPreviewImageId, "data/img/nocarpreview.png");
}

static void updateStatus()
{
    std::ostringstream oss;
    if (GfProfiles::isGuest())
    {
        oss << "Guest: records are not kept (choose a profile in the main menu)";
    }
    else
    {
        const GfProfiles::Stats stats = GfProfiles::stats(GfProfiles::currentId());
        oss << stats.strName << "   Winnings " << GfProfiles::formatMoney(stats.nWinnings)
            << "   Wins " << stats.nWins << " / " << stats.nRaces;
        if (!stats.vecHistory.empty())
        {
            const GfProfiles::HistoryEntry& last = stats.vecHistory[0];
            oss << "   Last: ";
            if (last.nPos > 0)
                oss << 'P' << last.nPos << " of " << last.nCars;
            else
                oss << "DNF";
            if (last.nPrize > 0)
                oss << " (+" << GfProfiles::formatMoney(last.nPrize) << ')';
        }
    }
    GfuiLabelSetText(ScrHandle, StatusLabelId, oss.str().c_str());
}

// Show the race as it is.
static void refresh()
{
    GfRace* pRace = race();
    GfDriver* pPlayer = player();
    GfRace::Parameters* pParams = sessionParams();
    const bool bPractice = isPractice();
    std::vector<std::string> vecChoices;

    // Mode.
    int nMode = 0;
    vecChoices.clear();
    for (int i = 0; i < NModes; i++)
    {
        vecChoices.push_back(ModeNames[i]);
        if (pRace->getManager() && pRace->getManager()->getId() == ModeIds[i])
            nMode = i;
    }
    setCombo(ModeComboId, vecChoices, nMode, true);

    // Track: its category, and the tracks in it.
    const GfTrack* pTrack = pRace->getTrack();
    const std::vector<std::string>& vecTrackCatIds = GfTracks::self()->getCategoryIds();
    const std::vector<std::string>& vecTrackCatNames = GfTracks::self()->getCategoryNames();
    VecTrackCatIds.clear();
    vecChoices.clear();
    int nSel = 0;
    for (size_t i = 0; i < vecTrackCatIds.size(); i++)
    {
        if (GfTracks::self()->getTracksInCategory(vecTrackCatIds[i]).empty())
            continue;
        if (pTrack && pTrack->getCategoryId() == vecTrackCatIds[i])
            nSel = (int)VecTrackCatIds.size();
        VecTrackCatIds.push_back(vecTrackCatIds[i]);
        vecChoices.push_back(capitalized(i < vecTrackCatNames.size()
                                         ? vecTrackCatNames[i].c_str() : vecTrackCatIds[i].c_str()));
    }
    setCombo(TrackCatComboId, vecChoices, nSel, true);

    VecTracks = pTrack ? GfTracks::self()->getTracksInCategory(pTrack->getCategoryId())
                       : std::vector<GfTrack*>();
    vecChoices.clear();
    nSel = 0;
    for (size_t i = 0; i < VecTracks.size(); i++)
    {
        if (VecTracks[i] == pTrack)
            nSel = (int)i;
        vecChoices.push_back(VecTracks[i]->getName());
    }
    setCombo(TrackComboId, vecChoices, nSel, true);

    if (pTrack)
    {
        GfuiStaticImageSet(ScrHandle, TrackOutlineImageId, pTrack->getOutlineFile().c_str());
        std::ostringstream oss;
        oss.setf(std::ios::fixed);
        oss.precision(2);
        oss << pTrack->getLength() / 1000.0f << " km, " << pTrack->getMaxNumOfPitSlots() << " pits";
        GfuiLabelSetText(ScrHandle, TrackInfoLabelId, oss.str().c_str());
    }

    // Car: its class, and the cars in it.
    const GfCar* pCar = pPlayer ? pPlayer->getCar() : 0;
    const std::vector<std::string>& vecCarCatIds = GfCars::self()->getCategoryIds();
    const std::vector<std::string>& vecCarCatNames = GfCars::self()->getCategoryNames();
    VecCarCatIds.clear();
    vecChoices.clear();
    nSel = 0;
    for (size_t i = 0; i < vecCarCatIds.size(); i++)
    {
        if (!pRace->acceptsCarCategory(vecCarCatIds[i])
            || GfCars::self()->getCarsInCategory(vecCarCatIds[i]).empty())
            continue;
        if (pCar && pCar->getCategoryId() == vecCarCatIds[i])
            nSel = (int)VecCarCatIds.size();
        VecCarCatIds.push_back(vecCarCatIds[i]);
        vecChoices.push_back(i < vecCarCatNames.size() ? vecCarCatNames[i] : vecCarCatIds[i]);
    }
    setCombo(CarCatComboId, vecChoices, nSel, pPlayer != 0);

    VecCars = pCar ? GfCars::self()->getCarsInCategory(pCar->getCategoryId()) : std::vector<GfCar*>();
    vecChoices.clear();
    nSel = 0;
    for (size_t i = 0; i < VecCars.size(); i++)
    {
        if (VecCars[i] == pCar)
            nSel = (int)i;
        vecChoices.push_back(VecCars[i]->getName());
    }
    setCombo(CarComboId, vecChoices, nSel, pPlayer != 0);

    if (pCar)
    {
        std::ostringstream oss;
        oss << (int)(pCar->getMaxPower() / 75.0f / 9.80665f + 0.5f) << " bhp, "
            << (int)(pCar->getMass() + 0.5f) << " kg";
        GfuiLabelSetText(ScrHandle, CarInfoLabelId, oss.str().c_str());
        setCarPreview(pPlayer);
    }
    else
    {
        GfuiLabelSetText(ScrHandle, CarInfoLabelId, "");
        GfuiStaticImageSet(ScrHandle, CarPreviewImageId, "data/img/nocarpreview.png");
    }

    // Laps.
    const bool bLaps = optionAvailable(RM_CONF_RACE_LEN);
    vecChoices.clear();
    nSel = 0;
    const int nLaps = pParams && pParams->nLaps > 0 ? pParams->nLaps : 3;
    for (int i = 0; i < NLapChoices; i++)
    {
        std::ostringstream oss;
        oss << LapChoices[i] << (LapChoices[i] == 1 ? " lap" : " laps");
        vecChoices.push_back(oss.str());
        if (abs(LapChoices[i] - nLaps) < abs(LapChoices[nSel] - nLaps))
            nSel = i;
    }
    setCombo(LapsComboId, vecChoices, nSel, bLaps);

    // Opponents, their skill, the player's start.
    vecChoices.clear();
    if (bPractice)
        vecChoices.push_back("None (practice)");
    else if (NMaxOpponents == 0)
        vecChoices.push_back("None for this car class");
    else
        for (int i = 0; i <= NMaxOpponents; i++)
        {
            std::ostringstream oss;
            oss << i;
            vecChoices.push_back(oss.str());
        }
    setCombo(OpponentsComboId, vecChoices, std::min(NOpponents, NMaxOpponents), !bPractice);

    vecChoices.clear();
    const std::vector<std::string>& vecSkills = GfProfiles::aiSkillLevelNames();
    for (size_t i = 0; i < vecSkills.size(); i++)
        vecChoices.push_back(capitalized(vecSkills[i].c_str()));
    setCombo(SkillComboId, vecChoices, GfProfiles::aiSkillLevel(), !bPractice);

    vecChoices.clear();
    for (int i = 0; i < NGridPos; i++)
        vecChoices.push_back(GridNames[i]);
    setCombo(GridComboId, vecChoices, bPractice ? 0 : GridPos, !bPractice);

    // Time of day.
    vecChoices.clear();
    VecTimeOfDay.clear();
    nSel = 0;
    if (optionAvailable(RM_CONF_TIME_OF_DAY))
    {
        const int nCur = pParams->eTimeOfDaySpec == GfRace::nTimeSpecNumber
            ? (int)GfRace::eTimeAfternoon : (int)pParams->eTimeOfDaySpec;
        for (int i = 0; i < GfRace::nTimeSpecNumber; i++)
        {
            if (i == nCur)
                nSel = (int)VecTimeOfDay.size();
            VecTimeOfDay.push_back(i);
            vecChoices.push_back(capitalized(TimeOfDayValues[i]));
        }
        setCombo(TimeComboId, vecChoices, nSel, true);
    }
    else
    {
        vecChoices.push_back("Daylight");
        setCombo(TimeComboId, vecChoices, 0, false);
    }

    // Rain.
    vecChoices.clear();
    if (optionAvailable(RM_CONF_RAIN_FALL))
    {
        const int nCur = pParams->eRainSpec == GfRace::nRainSpecNumber
            ? (int)GfRace::eRainNone : (int)pParams->eRainSpec;
        for (int i = 0; i < GfRace::nRainSpecNumber; i++)
            vecChoices.push_back(i == GfRace::eRainNone ? std::string("Dry")
                                 : capitalized(RainValues[i]) + (i == GfRace::eRainRandom ? "" : " rain"));
        setCombo(RainComboId, vecChoices, nCur, true);
    }
    else
    {
        vecChoices.push_back("Dry");
        setCombo(RainComboId, vecChoices, 0, false);
    }

    // Buttons.
    const bool bCanStart = pPlayer && pTrack && !pRace->getCompetitors().empty();
    GfuiEnable(ScrHandle, StartButtonId, bCanStart ? GFUI_ENABLE : GFUI_DISABLE);
    GfuiEnable(ScrHandle, GarageButtonId, pPlayer ? GFUI_ENABLE : GFUI_DISABLE);
    GfuiEnable(ScrHandle, CarSetupButtonId, pPlayer && pTrack ? GFUI_ENABLE : GFUI_DISABLE);

    updateStatus();
}

// Row call-backs ------------------------------------------------------------

static void onChangeMode(tComboBoxInfo* pInfo)
{
    if (pInfo->nPos >= (unsigned)NModes || ModeId == ModeIds[pInfo->nPos])
        return;

    GfRaceManager* pRaceMan = GfRaceManagers::self()->getRaceManager(ModeIds[pInfo->nPos]);
    if (!pRaceMan)
        return;

    // The new mode keeps the track and the car.
    GfTrack* pTrack = race()->getTrack();
    const GfCar* pCar = player() ? player()->getCar() : 0;

    storeRace();
    ModeId = ModeIds[pInfo->nPos];
    LmRaceEngine().selectRaceman(pRaceMan);
    LmRaceEngine().configureRace(/* bInteractive */ false);
    if (pTrack)
        pRaceMan->setEventTrack(0, pTrack);
    setupGrid(pCar);
    saveSettings();

    refresh();
}

static void setTrack(GfTrack* pTrack)
{
    if (!pTrack)
        return;

    // A track that can be loaded (or the next one that can).
    GfTrack* pUsable = GfTracks::self()->getFirstUsableTrack(pTrack->getCategoryId(), pTrack->getId());
    if (!pUsable)
        return;

    race()->getManager()->setEventTrack(0, pUsable);
    race()->setDirty();

    refresh();
}

static void onChangeTrackCat(tComboBoxInfo* pInfo)
{
    if (pInfo->nPos < VecTrackCatIds.size())
        setTrack(GfTracks::self()->getFirstUsableTrack(VecTrackCatIds[pInfo->nPos]));
}

static void onChangeTrack(tComboBoxInfo* pInfo)
{
    if (pInfo->nPos < VecTracks.size())
        setTrack(VecTracks[pInfo->nPos]);
}

static void setCar(const GfCar* pCar)
{
    GfDriver* pPlayer = player();
    if (!pCar || !pPlayer)
        return;

    // The new car's standard livery, unless the current one fits it too.
    const std::vector<GfDriverSkin> vecSkins = pPlayer->getPossibleSkins(pCar->getId());
    bool bSkinFits = false;
    for (size_t i = 0; i < vecSkins.size(); i++)
        if (vecSkins[i].getName() == pPlayer->getSkin().getName())
            bSkinFits = true;
    if (!bSkinFits)
        pPlayer->setSkin(vecSkins.empty() ? GfDriverSkin() : vecSkins[0]);

    // The opponents race the same class.
    setupGrid(pCar);

    refresh();
}

static void onChangeCarCat(tComboBoxInfo* pInfo)
{
    if (pInfo->nPos >= VecCarCatIds.size())
        return;

    const std::vector<GfCar*> vecCars = GfCars::self()->getCarsInCategory(VecCarCatIds[pInfo->nPos]);
    if (!vecCars.empty())
        setCar(vecCars[0]);
}

static void onChangeCar(tComboBoxInfo* pInfo)
{
    if (pInfo->nPos < VecCars.size())
        setCar(VecCars[pInfo->nPos]);
}

static void onChangeLaps(tComboBoxInfo* pInfo)
{
    GfRace::Parameters* pParams = sessionParams();
    if (!pParams || pInfo->nPos >= (unsigned)NLapChoices)
        return;

    pParams->nLaps = LapChoices[pInfo->nPos];
    pParams->nDistance = 0;
    pParams->nDuration = 0;
    race()->setDirty();
}

static void onChangeOpponents(tComboBoxInfo* pInfo)
{
    if (isPractice() || NMaxOpponents == 0)
        return;

    NOpponents = (int)pInfo->nPos;
    setupGrid(0);
    saveSettings();

    refresh();
}

static void onChangeSkill(tComboBoxInfo* pInfo)
{
    GfProfiles::setAISkillLevel((int)pInfo->nPos);
    updateStatus();
}

static void onChangeGrid(tComboBoxInfo* pInfo)
{
    if (isPractice() || pInfo->nPos >= (unsigned)NGridPos)
        return;

    GridPos = (int)pInfo->nPos;
    setupGrid(0);
    saveSettings();
}

static void onChangeTime(tComboBoxInfo* pInfo)
{
    GfRace::Parameters* pParams = sessionParams();
    if (!pParams || pInfo->nPos >= VecTimeOfDay.size())
        return;

    pParams->eTimeOfDaySpec = (GfRace::ETimeOfDaySpec)VecTimeOfDay[pInfo->nPos];
    race()->setDirty();
}

static void onChangeRain(tComboBoxInfo* pInfo)
{
    GfRace::Parameters* pParams = sessionParams();
    if (!pParams || pInfo->nPos >= (unsigned)GfRace::nRainSpecNumber)
        return;

    // As the race options screen does: rain means a cloudy sky.
    pParams->eRainSpec = (GfRace::ERainSpec)pInfo->nPos;
    pParams->eWeatherSpec = GfRace::eWeatherConfig;
    if (pParams->eRainSpec == GfRace::eRainRandom)
        pParams->eCloudsSpec = GfRace::eCloudsRandom;
    else if (pParams->eRainSpec != GfRace::eRainNone)
        pParams->eCloudsSpec = GfRace::eCloudsFull;
    race()->setDirty();
}

// Buttons -------------------------------------------------------------------

static void onStart(void*)
{
    GfDriver* pPlayer = player();
    if (!pPlayer || race()->getCompetitors().empty())
        return;

    saveSettings();

    // Saved to the race manager file by the race engine (ReStartNewRace),
    // now that the race is marked as changed.
    race()->setDirty();
    LmRaceEngine().startNewRace();
}

static void onGarage(void*)
{
    GfDriver* pPlayer = player();
    if (!pPlayer)
        return;

    if (!PGarageMenu)
        PGarageMenu = new RmGarageMenu;
    PGarageMenu->setPreviousMenuHandle(ScrHandle);
    PGarageMenu->runMenu(race(), pPlayer);
}

static void onCarSetup(void*)
{
    GfDriver* pPlayer = player();
    if (!pPlayer || !race()->getTrack())
        return;

    delete PCarSetupMenu;
    PCarSetupMenu = new CarSetupMenu;
    PCarSetupMenu->initialize(ScrHandle, race(), pPlayer);
    PCarSetupMenu->runMenu();
}

// A pad's X (GFUIK_PAD_X) on a row: customize it. The car rows: the car's
// set-up for this track; the other rows (track, laps, weather ...): the
// race options screen (laps, distance, duration, time, clouds, rain).
static tRmRaceParam RaceParams;

static void onRaceOptions(void*)
{
    const GfRaceManager* pRaceMan = race()->getManager();
    if (!pRaceMan || pRaceMan->getSessionCount() == 0)
        return;

    RaceParams.pRace = race();
    RaceParams.session = pRaceMan->getSessionName(0);
    RaceParams.prevScreen = ScrHandle;
    RaceParams.nextScreen = ScrHandle;
    RmRaceParamsMenu(&RaceParams);
}

static void onCustomize(void*)
{
    const int nFocusId = GfuiFocusGet(ScrHandle);
    if (nFocusId == CarCatComboId || nFocusId == CarComboId || nFocusId == CarSetupButtonId)
        onCarSetup(0);
    else if (nFocusId == GarageButtonId)
        onGarage(0);
    else
        onRaceOptions(0);
}

static void onOtherModes(void*)
{
    storeRace();
    saveSettings();

    // The race mode list (its activation resets the race engine).
    GfuiScreenActivate(RmRaceSelectMenuHandle);
}

static void onBack(void*)
{
    storeRace();
    saveSettings();

    // As leaving the race mode list does.
    LmRaceEngine().cleanup();
    LegacyMenu::self().shutdownGraphics(/*bUnloadModule=*/true);

    GfuiScreenActivate(MainMenuHandle);
}

static void onActivate(void*)
{
    GfLogTrace("Entering the race menu (%s)\n", ModeId.c_str());

    // Back from the car setup screen (as the garage does).
    delete PCarSetupMenu;
    PCarSetupMenu = 0;

    // The car may have changed in the garage: the grid follows it (and the
    // race options screen may have changed the race: setupGrid marks it).
    setupGrid(0);

    refresh();
}

// Screen --------------------------------------------------------------------

static void createScreen()
{
    ScrHandle = GfuiScreenCreate(NULL, NULL, onActivate, NULL, (tfuiCallback)NULL, 1);

    void* hparm = GfuiMenuLoad("racesetupmenu.xml");
    GfuiMenuCreateStaticControls(ScrHandle, hparm);

    ModeComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "ModeCombo", NULL, onChangeMode);
    TrackCatComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "TrackCatCombo", NULL, onChangeTrackCat);
    TrackComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "TrackCombo", NULL, onChangeTrack);
    CarCatComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "CarCatCombo", NULL, onChangeCarCat);
    CarComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "CarCombo", NULL, onChangeCar);
    LapsComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "LapsCombo", NULL, onChangeLaps);
    OpponentsComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "OpponentsCombo", NULL, onChangeOpponents);
    SkillComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "SkillCombo", NULL, onChangeSkill);
    GridComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "GridCombo", NULL, onChangeGrid);
    TimeComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "TimeCombo", NULL, onChangeTime);
    RainComboId = GfuiMenuCreateComboboxControl(ScrHandle, hparm, "RainCombo", NULL, onChangeRain);

    TrackOutlineImageId = GfuiMenuCreateStaticImageControl(ScrHandle, hparm, "TrackOutlineImage");
    TrackInfoLabelId = GfuiMenuCreateLabelControl(ScrHandle, hparm, "TrackInfoLabel");
    CarPreviewImageId = GfuiMenuCreateStaticImageControl(ScrHandle, hparm, "CarPreviewImage");
    CarInfoLabelId = GfuiMenuCreateLabelControl(ScrHandle, hparm, "CarInfoLabel");
    StatusLabelId = GfuiMenuCreateLabelControl(ScrHandle, hparm, "StatusLabel");

    GfuiMenuCreateButtonControl(ScrHandle, hparm, "BackButton", NULL, onBack);
    GfuiMenuCreateButtonControl(ScrHandle, hparm, "OtherModesButton", NULL, onOtherModes);
    GarageButtonId = GfuiMenuCreateButtonControl(ScrHandle, hparm, "GarageButton", NULL, onGarage);
    CarSetupButtonId = GfuiMenuCreateButtonControl(ScrHandle, hparm, "CarSetupButton", NULL, onCarSetup);
    StartButtonId = GfuiMenuCreateButtonControl(ScrHandle, hparm, "StartButton", NULL, onStart);

    GfParmReleaseHandle(hparm);

    // Enter presses the highlighted control (Start at first); Escape: back.
    GfuiMenuDefaultKeysAdd(ScrHandle);
    GfuiAddKey(ScrHandle, GFUIK_ESCAPE, "Back to the main menu", NULL, onBack, NULL);
    GfuiAddKey(ScrHandle, GFUIK_PAD_X, "Customize (a pad's X): the car's set-up, or the race options",
               NULL, onCustomize, NULL);
    GfuiAddKey(ScrHandle, GFUIK_PAD_START, "Start the race (a pad's Start)", NULL, onStart, NULL);
}

bool RmRaceSetupHandles(const std::string& strRaceManId)
{
    for (int i = 0; i < NModes; i++)
        if (strRaceManId == ModeIds[i])
            return true;
    return false;
}

void RmRaceSetupStart(void* pMainMenu)
{
    MainMenuHandle = pMainMenu;

    loadSettings();
    GfRaceManager* pRaceMan = GfRaceManagers::self()->getRaceManager(ModeId);
    if (!pRaceMan)
    {
        // No such mode: the race mode list.
        GfuiScreenActivate(RmRaceSelectMenuHandle);
        return;
    }

    // As choosing the mode in the race mode list does: the race engine then
    // enters its configuration state, which shows this screen (RmRaceSetupMenu).
    LmRaceEngine().reset();
    LmRaceEngine().selectRaceman(pRaceMan);
    LmRaceEngine().configureRace(/* bInteractive */ true);
}

void RmRaceSetupMenu()
{
    if (!ScrHandle)
    {
        loadSettings();
        createScreen();
    }

    // Entered from the race mode list, or back from a race.
    if (!MainMenuHandle)
        MainMenuHandle = RmRaceSelectMenuHandle;
    const GfRaceManager* pRaceMan = race()->getManager();
    if (pRaceMan)
        ModeId = pRaceMan->getId();

    GfuiScreenActivate(ScrHandle);

    // Start highlighted: Enter / a pad's A races at once.
    GfuiFocusSet(ScrHandle, StartButtonId);
}

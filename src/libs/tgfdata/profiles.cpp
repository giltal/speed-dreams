/***************************************************************************

    file                 : profiles.cpp
    copyright            : (C) 2026 RPI5 Race Simulator

 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <sstream>
#ifndef _WIN32
#include <unistd.h>
#include <sys/stat.h>
#endif

#include <portability.h>
#include <tgf.h>
#include <raceman.h>
#include <robot.h>

#include "profiles.h"


const char* const GfProfiles::GuestName = "Guest";

static const char* ProfilesSubDir = "profiles/";
static const char* ProfileFile = "profile.xml";
static const char* LastFile = "last"; // in ProfilesSubDir; see GfApplication::parseOptions
static const char* HumanFile = "drivers/human/human.xml";
static const char* AISkillFile = "config/raceman/extra/skill.xml";

// The AI skill levels of the AI options menu (aiconfig.cpp), hardest last.
static const float AISkillValues[] = { 30.0f, 20.0f, 10.0f, 7.0f, 3.0f, 0.0f };
static const int NAISkillLevels = sizeof(AISkillValues) / sizeof(AISkillValues[0]);

// What a new profile takes from the Guest's settings: the display, sound,
// graphics and game options, and the driver with its controls (the rest is
// set up from the installed defaults when the game starts in it).
static const char* const SettingsToCopy[] =
{
    "config/screen.xml", "config/sound.xml", "config/graph.xml",
    "config/raceengine.xml", "config/simuconfig.xml",
    "config/raceman/extra/skill.xml",
    "drivers/human/human.xml", "drivers/human/preferences.xml",
};

// Downloaded cars and tracks (the Downloads screen installs them in the
// current user settings dir) are shared: they live in the Guest's dir, and a
// profile's dir has symbolic links to them, so every profile sees them and
// nothing is downloaded twice. racesim-session moves what a profile
// downloaded before into the Guest's dir and links it the same way.
static const char* const SharedDirs[] = { "cars", "tracks" };

// Records kept for the last races.
static const int NHistory = 20;


static std::string lowerCase(const std::string& str)
{
    std::string strLow(str);
    for (size_t i = 0; i < strLow.size(); i++)
        strLow[i] = (char)tolower((unsigned char)strLow[i]);
    return strLow;
}

static std::string today()
{
    char buf[16];
    const time_t t = time(NULL);
    strftime(buf, sizeof(buf), "%Y-%m-%d", localtime(&t));
    return buf;
}

static std::string parentDir(const std::string& strPath)
{
    const size_t n = strPath.rfind('/');
    return n == std::string::npos ? "" : strPath.substr(0, n + 1);
}

std::string GfProfiles::guestDir()
{
    std::string strLocal(GfLocalDir() ? GfLocalDir() : "");
    if (!strLocal.empty() && strLocal[strLocal.size() - 1] != '/')
        strLocal += '/';

    // <guest dir>profiles/<id>/
    const std::string strSub = std::string("/") + ProfilesSubDir;
    const size_t n = strLocal.rfind(strSub);
    if (n != std::string::npos
        && strLocal.find('/', n + strSub.size()) == strLocal.size() - 1)
        return strLocal.substr(0, n + 1);

    return strLocal;
}

std::string GfProfiles::dirOf(const std::string& strId)
{
    if (strId.empty())
        return guestDir();

    return guestDir() + ProfilesSubDir + strId + '/';
}

std::string GfProfiles::currentId()
{
    std::string strLocal(GfLocalDir() ? GfLocalDir() : "");
    if (!strLocal.empty() && strLocal[strLocal.size() - 1] != '/')
        strLocal += '/';

    const std::string strProfiles = guestDir() + ProfilesSubDir;
    if (strLocal.size() > strProfiles.size()
        && strLocal.compare(0, strProfiles.size(), strProfiles) == 0)
        return strLocal.substr(strProfiles.size(), strLocal.size() - strProfiles.size() - 1);

    return "";
}

bool GfProfiles::isGuest()
{
    return currentId().empty();
}

static std::string readName(const std::string& strDir)
{
    const std::string strFile = strDir + ProfileFile;
    if (!GfFileExists(strFile.c_str()))
        return "";

    void* hparm = GfParmReadFile(strFile.c_str(), GFPARM_RMODE_STD | GFPARM_RMODE_REREAD);
    if (!hparm)
        return "";
    const std::string strName = GfParmGetStr(hparm, "Profile", "name", "");
    GfParmReleaseHandle(hparm);

    return strName;
}

std::string GfProfiles::currentName()
{
    const std::string strId = currentId();
    if (strId.empty())
        return GuestName;

    const std::string strName = readName(dirOf(strId));

    return strName.empty() ? strId : strName;
}

std::vector<GfProfiles::Profile> GfProfiles::list()
{
    std::vector<Profile> vecProfiles;

    const std::string strProfiles = guestDir() + ProfilesSubDir;
    tFList* pList = GfDirGetList(strProfiles.c_str());
    if (pList)
    {
        tFList* pCur = pList;
        do
        {
            if (pCur->name && pCur->name[0] != '.')
            {
                Profile profile;
                profile.strId = pCur->name;
                profile.strDir = strProfiles + pCur->name + '/';
                profile.strName = readName(profile.strDir);
                if (!profile.strName.empty())
                    vecProfiles.push_back(profile);
            }
            pCur = pCur->next;
        } while (pCur != pList);
        GfDirFreeList(pList, NULL, true, true);
    }

    std::sort(vecProfiles.begin(), vecProfiles.end(),
              [](const Profile& a, const Profile& b)
              { return lowerCase(a.strName) < lowerCase(b.strName); });

    Profile guest;
    guest.strName = GuestName;
    guest.strDir = guestDir();
    vecProfiles.insert(vecProfiles.begin(), guest);

    return vecProfiles;
}

std::string GfProfiles::checkName(const std::string& strName, const std::string& strIgnoreId)
{
    if (strName.empty())
        return "Enter a name";
    if (strName.size() > MaxNameLength)
        return "The name is too long";
    if (strName[0] == ' ' || strName[strName.size() - 1] == ' ')
        return "No space at the start or the end";
    for (size_t i = 0; i < strName.size(); i++)
    {
        const char c = strName[i];
        if (!isalnum((unsigned char)c) && c != ' ' && c != '-' && c != '_' && c != '.')
            return "Letters, digits, space, - _ . only";
    }

    const std::string strLow = lowerCase(strName);
    if (strLow == lowerCase(GuestName))
        return "That name is taken";
    const std::vector<Profile> vecProfiles = list();
    for (size_t i = 1; i < vecProfiles.size(); i++)
        if (vecProfiles[i].strId != strIgnoreId && lowerCase(vecProfiles[i].strName) == strLow)
            return "That name is taken";

    return "";
}

static bool setDriverName(const std::string& strDir, const std::string& strName)
{
    const std::string strFile = strDir + HumanFile;
    if (!GfFileExists(strFile.c_str()))
        return true; // Set up from the installed defaults at the first start.

    void* hparm = GfParmReadFile(strFile.c_str(), GFPARM_RMODE_STD | GFPARM_RMODE_REREAD);
    if (!hparm)
        return false;

    std::ostringstream ossPath;
    ossPath << ROB_SECT_ROBOTS << '/' << ROB_LIST_INDEX << '/' << 1;
    GfParmSetStr(hparm, ossPath.str().c_str(), ROB_ATTR_NAME, strName.c_str());
    const bool bOk = GfParmWriteFile(NULL, hparm, "human") == 0;
    GfParmReleaseHandle(hparm);

    return bOk;
}

static bool setProfileName(const std::string& strDir, const std::string& strName)
{
    const std::string strFile = strDir + ProfileFile;
    void* hparm = GfParmReadFile(strFile.c_str(),
                                 GFPARM_RMODE_STD | GFPARM_RMODE_CREAT | GFPARM_RMODE_REREAD);
    if (!hparm)
        return false;

    GfParmSetStr(hparm, "Profile", "name", strName.c_str());
    if (!*GfParmGetStr(hparm, "Profile", "created", ""))
        GfParmSetStr(hparm, "Profile", "created", today().c_str());
    const bool bOk = GfParmWriteFile(NULL, hparm, "Profile") == 0;
    GfParmReleaseHandle(hparm);

    return bOk;
}

// Link a profile's dir to the shared downloads (see SharedDirs).
static void linkSharedDirs(const std::string& strDir)
{
#ifndef _WIN32
    const std::string strGuest = GfProfiles::guestDir();
    for (size_t i = 0; i < sizeof(SharedDirs) / sizeof(SharedDirs[0]); i++)
    {
        GfDirCreate((strGuest + SharedDirs[i]).c_str());
        const std::string strLink = strDir + SharedDirs[i];
        struct stat st;
        if (lstat(strLink.c_str(), &st) == 0)
            continue; // There already (racesim-session moves a real dir's content).
        // <guest dir>profiles/<id>/<dir> -> ../../<dir>
        const std::string strTarget = std::string("../../") + SharedDirs[i];
        if (symlink(strTarget.c_str(), strLink.c_str()))
            GfLogError("Could not link %s to %s\n", strLink.c_str(), strTarget.c_str());
    }
#endif
}

// Unlink them (rmdir_r does not follow links either; this is belt and braces).
static void unlinkSharedDirs(const std::string& strDir)
{
#ifndef _WIN32
    for (size_t i = 0; i < sizeof(SharedDirs) / sizeof(SharedDirs[0]); i++)
    {
        const std::string strLink = strDir + SharedDirs[i];
        struct stat st;
        if (lstat(strLink.c_str(), &st) == 0 && S_ISLNK(st.st_mode))
            unlink(strLink.c_str());
    }
#endif
}

std::string GfProfiles::create(const std::string& strName)
{
    if (!checkName(strName).empty())
        return "";

    // A new id: p1, p2, ...
    std::string strId, strDir;
    for (int n = 1; n < 1000; n++)
    {
        std::ostringstream ossId;
        ossId << 'p' << n;
        if (!GfDirExists(dirOf(ossId.str()).c_str()))
        {
            strId = ossId.str();
            strDir = dirOf(strId);
            break;
        }
    }
    if (strId.empty() || GfDirCreate(strDir.c_str()) != GF_DIR_CREATED)
    {
        GfLogError("Could not create the profile dir %s\n", strDir.c_str());
        return "";
    }

    const std::string strGuest = guestDir();
    for (size_t i = 0; i < sizeof(SettingsToCopy) / sizeof(SettingsToCopy[0]); i++)
    {
        const std::string strSrc = strGuest + SettingsToCopy[i];
        const std::string strTgt = strDir + SettingsToCopy[i];
        if (!GfFileExists(strSrc.c_str()))
            continue;
        GfDirCreate(parentDir(strTgt).c_str());
        if (!GfFileCopy(strSrc.c_str(), strTgt.c_str()))
            GfLogWarning("Could not copy %s to %s\n", strSrc.c_str(), strTgt.c_str());
    }

    linkSharedDirs(strDir);

    if (!setDriverName(strDir, strName) || !setProfileName(strDir, strName))
    {
        unlinkSharedDirs(strDir);
        portability::rmdir_r(strDir.c_str());
        return "";
    }

    GfLogInfo("Created profile '%s' in %s\n", strName.c_str(), strDir.c_str());

    return strId;
}

bool GfProfiles::rename(const std::string& strId, const std::string& strName)
{
    if (strId.empty() || !checkName(strName, strId).empty())
        return false;

    const std::string strDir = dirOf(strId);

    return setDriverName(strDir, strName) && setProfileName(strDir, strName);
}

bool GfProfiles::remove(const std::string& strId)
{
    if (strId.empty() || strId.find('/') != std::string::npos || strId[0] == '.')
        return false;

    const std::string strDir = dirOf(strId);
    if (!GfDirExists(strDir.c_str()))
        return false;

    GfLogInfo("Deleting profile %s (%s)\n", strId.c_str(), strDir.c_str());

    unlinkSharedDirs(strDir); // The downloads stay, for the others.

    return portability::rmdir_r(strDir.c_str()) == 0;
}

void GfProfiles::setLast(const std::string& strId)
{
    const std::string strDir = guestDir() + ProfilesSubDir;
    GfDirCreate(strDir.c_str());

    const std::string strFile = strDir + LastFile;
    FILE* pFile = fopen(strFile.c_str(), "w");
    if (!pFile)
    {
        GfLogError("Could not write %s\n", strFile.c_str());
        return;
    }
    fprintf(pFile, "%s\n", strId.c_str());
    fclose(pFile);
}

int GfProfiles::aiSkillLevel()
{
    void* hparm = GfParmReadFileLocal(AISkillFile, GFPARM_RMODE_REREAD | GFPARM_RMODE_CREAT);
    const float fValue = GfParmGetNum(hparm, "skill", "level", 0, AISkillValues[0]);
    GfParmReleaseHandle(hparm);

    for (int i = 0; i < NAISkillLevels; i++)
        if (fValue >= AISkillValues[i])
            return i;

    return NAISkillLevels - 1;
}

void GfProfiles::setAISkillLevel(int nLevel)
{
    if (nLevel < 0 || nLevel >= NAISkillLevels)
        return;

    void* hparm = GfParmReadFileLocal(AISkillFile, GFPARM_RMODE_REREAD | GFPARM_RMODE_CREAT);
    GfParmSetNum(hparm, "skill", "level", 0, AISkillValues[nLevel]);
    GfParmWriteFile(NULL, hparm, "Skill");
    GfParmReleaseHandle(hparm);
}

const std::vector<std::string>& GfProfiles::aiSkillLevelNames()
{
    static const char* apszNames[] = ROB_VALS_LEVEL;
    static std::vector<std::string> vecNames(apszNames, apszNames + NAISkillLevels);

    return vecNames;
}

int GfProfiles::prize(const Session& s)
{
    if (s.nType != RM_TYPE_RACE || !s.bEnded || !s.bFinished || s.nCars < 2 || s.nPos < 1)
        return 0;

    // The winner's share, then down the field.
    static const double aShares[] = { 1.0, 0.6, 0.4, 0.3, 0.2, 0.15, 0.1 };
    const int nShares = sizeof(aShares) / sizeof(aShares[0]);
    const double dShare = s.nPos <= nShares ? aShares[s.nPos - 1] : 0.05;

    // More for more opponents, longer races and harder opponents.
    const int nOpponents = std::min(s.nCars - 1, 10);
    const double dField = 0.3 + 0.07 * nOpponents;
    const double dLength = std::max(0.4, std::min(3.0, s.nRaceLaps / 5.0));
    static const double aSkill[NAISkillLevels] = { 0.3, 0.45, 0.6, 0.8, 1.0, 1.3 };
    const double dSkill = aSkill[std::max(0, std::min(NAISkillLevels - 1, s.nAISkill))];

    const int nPrize = (int)(1000.0 * dShare * dField * dLength * dSkill / 10.0 + 0.5) * 10;

    return std::max(0, nPrize);
}

int GfProfiles::record(const Session& s)
{
    if (isGuest())
        return 0;

    const std::string strFile = std::string(GfLocalDir()) + ProfileFile;
    void* hparm = GfParmReadFile(strFile.c_str(),
                                 GFPARM_RMODE_STD | GFPARM_RMODE_CREAT | GFPARM_RMODE_REREAD);
    if (!hparm)
        return 0;

    const std::string strDate = today();
    const bool bRace = s.nType == RM_TYPE_RACE;
    const bool bCounts = s.nCars > 1; // wins and podiums need opponents
    const int nPrize = prize(s);

    // Totals.
    const char* pszTotals = "Totals";
    GfParmSetNum(hparm, pszTotals, "laps", 0,
                 GfParmGetNum(hparm, pszTotals, "laps", 0, 0) + std::max(0, s.nLaps));
    GfParmSetNum(hparm, pszTotals, "distance", "km",
                 GfParmGetNum(hparm, pszTotals, "distance", "km", 0)
                 + (tdble)std::max(0.0, s.dDistance / 1000.0));
    if (!bRace && s.nLaps > 0)
        GfParmSetNum(hparm, pszTotals, "sessions", 0,
                     GfParmGetNum(hparm, pszTotals, "sessions", 0, 0) + 1);
    if (bRace && s.bEnded)
    {
        GfParmSetNum(hparm, pszTotals, "races", 0,
                     GfParmGetNum(hparm, pszTotals, "races", 0, 0) + 1);
        if (s.bFinished && bCounts && s.nPos == 1)
            GfParmSetNum(hparm, pszTotals, "wins", 0,
                         GfParmGetNum(hparm, pszTotals, "wins", 0, 0) + 1);
        if (s.bFinished && bCounts && s.nPos >= 1 && s.nPos <= 3)
            GfParmSetNum(hparm, pszTotals, "podiums", 0,
                         GfParmGetNum(hparm, pszTotals, "podiums", 0, 0) + 1);
        GfParmSetNum(hparm, pszTotals, "winnings", 0,
                     GfParmGetNum(hparm, pszTotals, "winnings", 0, 0) + nPrize);
    }

    // The track.
    const std::string strTrack = std::string("Tracks/") + s.strTrackId;
    GfParmSetStr(hparm, strTrack.c_str(), "name", s.strTrackName.c_str());
    if (bRace && s.bEnded)
    {
        GfParmSetNum(hparm, strTrack.c_str(), "races", 0,
                     GfParmGetNum(hparm, strTrack.c_str(), "races", 0, 0) + 1);
        if (s.bFinished && bCounts && s.nPos == 1)
            GfParmSetNum(hparm, strTrack.c_str(), "wins", 0,
                         GfParmGetNum(hparm, strTrack.c_str(), "wins", 0, 0) + 1);
        const int nBestPos = (int)GfParmGetNum(hparm, strTrack.c_str(), "best position", 0, 0);
        if (s.bFinished && bCounts && s.nPos >= 1 && (nBestPos == 0 || s.nPos < nBestPos))
            GfParmSetNum(hparm, strTrack.c_str(), "best position", 0, (tdble)s.nPos);
    }

    // Best laps: on the track, and with this car on it.
    if (s.dBestLap > 0)
    {
        const double dBest = GfParmGetNum(hparm, strTrack.c_str(), "best lap", "s", 0);
        if (dBest <= 0 || s.dBestLap < dBest)
        {
            GfParmSetNum(hparm, strTrack.c_str(), "best lap", "s", (tdble)s.dBestLap);
            GfParmSetStr(hparm, strTrack.c_str(), "best lap car", s.strCarName.c_str());
            GfParmSetStr(hparm, strTrack.c_str(), "best lap date", strDate.c_str());
            GfLogInfo("Profile record: %s on %s (%s)\n", formatLapTime(s.dBestLap).c_str(),
                      s.strTrackName.c_str(), s.strCarName.c_str());
        }

        const std::string strCar = strTrack + "/Cars/" + s.strCarId;
        const double dCarBest = GfParmGetNum(hparm, strCar.c_str(), "best lap", "s", 0);
        GfParmSetStr(hparm, strCar.c_str(), "name", s.strCarName.c_str());
        if (dCarBest <= 0 || s.dBestLap < dCarBest)
            GfParmSetNum(hparm, strCar.c_str(), "best lap", "s", (tdble)s.dBestLap);
    }

    // The last races, newest first.
    if (bRace && s.bEnded)
    {
        std::vector<HistoryEntry> vecHistory;
        HistoryEntry entry;
        entry.strDate = strDate;
        entry.strTrackName = s.strTrackName;
        entry.strCarName = s.strCarName;
        entry.nPos = s.bFinished ? s.nPos : 0;
        entry.nCars = s.nCars;
        entry.nPrize = nPrize;
        entry.dBestLap = s.dBestLap;
        vecHistory.push_back(entry);

        const int nOld = GfParmGetEltNb(hparm, "History");
        for (int i = 1; i <= nOld && (int)vecHistory.size() < NHistory; i++)
        {
            std::ostringstream ossPath;
            ossPath << "History/" << i;
            const std::string strPath = ossPath.str();
            entry.strDate = GfParmGetStr(hparm, strPath.c_str(), "date", "");
            entry.strTrackName = GfParmGetStr(hparm, strPath.c_str(), "track", "");
            entry.strCarName = GfParmGetStr(hparm, strPath.c_str(), "car", "");
            entry.nPos = (int)GfParmGetNum(hparm, strPath.c_str(), "position", 0, 0);
            entry.nCars = (int)GfParmGetNum(hparm, strPath.c_str(), "cars", 0, 0);
            entry.nPrize = (int)GfParmGetNum(hparm, strPath.c_str(), "prize", 0, 0);
            entry.dBestLap = GfParmGetNum(hparm, strPath.c_str(), "best lap", "s", 0);
            vecHistory.push_back(entry);
        }

        GfParmListClean(hparm, "History");
        for (size_t i = 0; i < vecHistory.size(); i++)
        {
            std::ostringstream ossPath;
            ossPath << "History/" << i + 1;
            const std::string strPath = ossPath.str();
            GfParmSetStr(hparm, strPath.c_str(), "date", vecHistory[i].strDate.c_str());
            GfParmSetStr(hparm, strPath.c_str(), "track", vecHistory[i].strTrackName.c_str());
            GfParmSetStr(hparm, strPath.c_str(), "car", vecHistory[i].strCarName.c_str());
            GfParmSetNum(hparm, strPath.c_str(), "position", 0, (tdble)vecHistory[i].nPos);
            GfParmSetNum(hparm, strPath.c_str(), "cars", 0, (tdble)vecHistory[i].nCars);
            GfParmSetNum(hparm, strPath.c_str(), "prize", 0, (tdble)vecHistory[i].nPrize);
            GfParmSetNum(hparm, strPath.c_str(), "best lap", "s", (tdble)vecHistory[i].dBestLap);
        }
    }

    GfParmWriteFile(NULL, hparm, "Profile");
    GfParmReleaseHandle(hparm);

    if (nPrize > 0)
        GfLogInfo("Profile prize: %s for P%d of %d at %s\n", formatMoney(nPrize).c_str(),
                  s.nPos, s.nCars, s.strTrackName.c_str());

    return nPrize;
}

GfProfiles::Stats GfProfiles::stats(const std::string& strId)
{
    Stats stats;
    stats.nRaces = stats.nWins = stats.nPodiums = stats.nSessions = stats.nLaps = 0;
    stats.dDistance = 0;
    stats.nWinnings = 0;
    stats.strName = strId.empty() ? GuestName : strId;

    const std::string strFile = dirOf(strId) + ProfileFile;
    if (!GfFileExists(strFile.c_str()))
        return stats;

    void* hparm = GfParmReadFile(strFile.c_str(), GFPARM_RMODE_STD | GFPARM_RMODE_REREAD);
    if (!hparm)
        return stats;

    stats.strName = GfParmGetStr(hparm, "Profile", "name", stats.strName.c_str());
    stats.strCreated = GfParmGetStr(hparm, "Profile", "created", "");
    stats.nRaces = (int)GfParmGetNum(hparm, "Totals", "races", 0, 0);
    stats.nWins = (int)GfParmGetNum(hparm, "Totals", "wins", 0, 0);
    stats.nPodiums = (int)GfParmGetNum(hparm, "Totals", "podiums", 0, 0);
    stats.nSessions = (int)GfParmGetNum(hparm, "Totals", "sessions", 0, 0);
    stats.nLaps = (int)GfParmGetNum(hparm, "Totals", "laps", 0, 0);
    stats.dDistance = GfParmGetNum(hparm, "Totals", "distance", "km", 0) * 1000.0;
    stats.nWinnings = (long)GfParmGetNum(hparm, "Totals", "winnings", 0, 0);

    // The tracks (ids first: the list cursor of a section is its own).
    std::vector<std::string> vecTrackIds;
    if (GfParmListSeekFirst(hparm, "Tracks") == 0)
    {
        do
            vecTrackIds.push_back(GfParmListGetCurEltName(hparm, "Tracks"));
        while (GfParmListSeekNext(hparm, "Tracks") == 0);
    }
    for (size_t i = 0; i < vecTrackIds.size(); i++)
    {
        const std::string strTrack = "Tracks/" + vecTrackIds[i];
        TrackRecord rec;
        rec.strTrackId = vecTrackIds[i];
        rec.strTrackName = GfParmGetStr(hparm, strTrack.c_str(), "name", vecTrackIds[i].c_str());
        rec.strCarName = GfParmGetStr(hparm, strTrack.c_str(), "best lap car", "");
        rec.strDate = GfParmGetStr(hparm, strTrack.c_str(), "best lap date", "");
        rec.dBestLap = GfParmGetNum(hparm, strTrack.c_str(), "best lap", "s", 0);
        rec.nRaces = (int)GfParmGetNum(hparm, strTrack.c_str(), "races", 0, 0);
        rec.nWins = (int)GfParmGetNum(hparm, strTrack.c_str(), "wins", 0, 0);
        rec.nBestPos = (int)GfParmGetNum(hparm, strTrack.c_str(), "best position", 0, 0);

        const std::string strCars = strTrack + "/Cars";
        if (GfParmListSeekFirst(hparm, strCars.c_str()) == 0)
        {
            do
            {
                CarRecord car;
                car.strCarId = GfParmListGetCurEltName(hparm, strCars.c_str());
                car.strCarName = GfParmGetCurStr(hparm, strCars.c_str(), "name", car.strCarId.c_str());
                car.dBestLap = GfParmGetCurNum(hparm, strCars.c_str(), "best lap", "s", 0);
                rec.vecCars.push_back(car);
            }
            while (GfParmListSeekNext(hparm, strCars.c_str()) == 0);
        }
        std::sort(rec.vecCars.begin(), rec.vecCars.end(),
                  [](const CarRecord& a, const CarRecord& b) { return a.dBestLap < b.dBestLap; });

        stats.vecTracks.push_back(rec);
    }
    std::sort(stats.vecTracks.begin(), stats.vecTracks.end(),
              [](const TrackRecord& a, const TrackRecord& b)
              { return lowerCase(a.strTrackName) < lowerCase(b.strTrackName); });

    const int nHistory = GfParmGetEltNb(hparm, "History");
    for (int i = 1; i <= nHistory; i++)
    {
        std::ostringstream ossPath;
        ossPath << "History/" << i;
        const std::string strPath = ossPath.str();
        HistoryEntry entry;
        entry.strDate = GfParmGetStr(hparm, strPath.c_str(), "date", "");
        entry.strTrackName = GfParmGetStr(hparm, strPath.c_str(), "track", "");
        entry.strCarName = GfParmGetStr(hparm, strPath.c_str(), "car", "");
        entry.nPos = (int)GfParmGetNum(hparm, strPath.c_str(), "position", 0, 0);
        entry.nCars = (int)GfParmGetNum(hparm, strPath.c_str(), "cars", 0, 0);
        entry.nPrize = (int)GfParmGetNum(hparm, strPath.c_str(), "prize", 0, 0);
        entry.dBestLap = GfParmGetNum(hparm, strPath.c_str(), "best lap", "s", 0);
        stats.vecHistory.push_back(entry);
    }

    GfParmReleaseHandle(hparm);

    return stats;
}

std::string GfProfiles::formatLapTime(double dSeconds)
{
    if (dSeconds <= 0)
        return "--:--.---";

    const long nMs = (long)(dSeconds * 1000.0 + 0.5);
    char buf[32];
    snprintf(buf, sizeof(buf), "%ld:%02ld.%03ld", nMs / 60000, (nMs / 1000) % 60, nMs % 1000);

    return buf;
}

std::string GfProfiles::formatMoney(long nAmount)
{
    std::string strDigits = std::to_string(nAmount < 0 ? -nAmount : nAmount);
    for (int i = (int)strDigits.size() - 3; i > 0; i -= 3)
        strDigits.insert(i, ",");

    return (nAmount < 0 ? "-$" : "$") + strDigits;
}

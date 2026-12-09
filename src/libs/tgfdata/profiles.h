/***************************************************************************

    file                 : profiles.h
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

/** @file
    Player profiles, with their records and winnings.

    A profile is a user settings dir of its own: <guest dir>/profiles/<id>/,
    which the game is started with (--localdir) when that profile is chosen.
    The Guest is the default user settings dir (no --localdir). The game
    starts as the profile played last (profiles/last), the Guest at first.
    Switching profiles restarts the game.

    Downloaded cars and tracks are shared: they live in the Guest's dir, and
    a profile's cars/ and tracks/ are symbolic links to them (made by
    create(); racesim-session links older profiles).

    A profile keeps its records in profile.xml in its dir: totals, the best
    lap on each track (and with each car there), and the last races. The
    Guest keeps none.
*/

#ifndef __TGFPROFILES_H__
#define __TGFPROFILES_H__

#include <string>
#include <vector>

#include "tgfdata.h"


class TGFDATA_API GfProfiles
{
public:

    struct Profile
    {
        std::string strId;   // "" for the Guest
        std::string strName;
        std::string strDir;  // with a trailing '/'
    };

    static const char* const GuestName;
    static const unsigned MaxNameLength = 16;

    //! The Guest's user settings dir (the default local dir), with a trailing '/'.
    static std::string guestDir();

    //! The user settings dir of a profile ("" = the Guest).
    static std::string dirOf(const std::string& strId);

    //! The profile the game runs as now.
    static std::string currentId();
    static bool isGuest();
    static std::string currentName();

    //! All the profiles: the Guest first, then the others by name.
    static std::vector<Profile> list();

    //! "" if the name can be used (for a new profile, or to rename strId), else why not.
    static std::string checkName(const std::string& strName,
                                 const std::string& strIgnoreId = "");

    //! Create a profile (settings copied from the Guest's); its id, or "" on failure.
    static std::string create(const std::string& strName);

    //! Rename a profile (and its driver).
    static bool rename(const std::string& strId, const std::string& strName);

    //! Delete a profile and all its data.
    static bool remove(const std::string& strId);

    //! Remember the profile to start as next time ("" = the Guest): the game
    //! reads <guest dir>profiles/last when started with no --localdir
    //! (GfApplication::parseOptions).
    static void setLast(const std::string& strId);

    //! The AI opponents' skill (config/raceman/extra/skill.xml) as a level index,
    //! 0 (arcade) to 5 (pro); and its names.
    static int aiSkillLevel();
    static void setAISkillLevel(int nLevel);
    static const std::vector<std::string>& aiSkillLevelNames();

    //! One session of the profile's driver.
    struct Session
    {
        int nType;           // RM_TYPE_PRACTICE, RM_TYPE_QUALIF or RM_TYPE_RACE
        bool bEnded;         // ended normally (not abandoned or restarted)
        std::string strTrackId, strTrackName, strCarId, strCarName;
        double dBestLap;     // s, 0 if no lap
        int nLaps;           // laps completed
        double dDistance;    // m
        int nPos, nCars;     // finishing position, number of cars
        int nRaceLaps;       // the race's laps (RM_TYPE_RACE)
        bool bFinished;      // took the chequered flag (RM_TYPE_RACE)
        int nAISkill;        // aiSkillLevel() for the race
    };

    //! The prize money for a race session (0 if none).
    static int prize(const Session& session);

    //! Add a session to the current profile's records (nothing for the Guest).
    //! @return the prize money won.
    static int record(const Session& session);

    struct CarRecord
    {
        std::string strCarId, strCarName;
        double dBestLap;
    };

    struct TrackRecord
    {
        std::string strTrackId, strTrackName, strCarName, strDate;
        double dBestLap;     // 0 if none
        int nRaces, nWins, nBestPos;
        std::vector<CarRecord> vecCars;
    };

    struct HistoryEntry
    {
        std::string strDate, strTrackName, strCarName;
        int nPos, nCars, nPrize;
        double dBestLap;
    };

    struct Stats
    {
        std::string strName, strCreated;
        int nRaces, nWins, nPodiums, nSessions, nLaps;
        double dDistance;    // m
        long nWinnings;
        std::vector<TrackRecord> vecTracks;   // by track name
        std::vector<HistoryEntry> vecHistory; // newest first
    };

    //! The records of a profile.
    static Stats stats(const std::string& strId);

    //! "1:23.456" (or "--:--.---" for 0).
    static std::string formatLapTime(double dSeconds);

    //! "$12,345".
    static std::string formatMoney(long nAmount);
};

#endif /* __TGFPROFILES_H__ */

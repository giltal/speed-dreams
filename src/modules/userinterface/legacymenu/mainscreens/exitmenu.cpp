/***************************************************************************

    file                 : exitmenu.cpp
    created              : Sat Mar 18 23:42:12 CET 2000
    copyright            : (C) 2000 by Eric Espie
    email                : torcs@free.fr

 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include <cstdio>
#include <cstdlib>

#include <tgfclient.h>

#include "legacymenu.h"

#include "exitmenu.h"
#include "mainmenu.h"


static void *MenuHandle = NULL;
static int NoButtonId = -1;

static void
onAcceptExit(void * /* dummy */)
{
	// On the appliance, quitting shuts the machine down: the session script
	// (racesim-session) names a flag file, and powers off when the game has
	// exited (normally, so that the settings are saved) and left it there.
	const char *pszPowerOffFlag = getenv("RACESIM_POWEROFF_FLAG");
	if (pszPowerOffFlag && *pszPowerOffFlag)
	{
		FILE *pFile = fopen(pszPowerOffFlag, "w");
		if (pFile)
			fclose(pFile);
		else
			GfLogError("Could not create %s: no power off\n", pszPowerOffFlag);
		GfLogInfo("Quitting to power off\n");
	}

	LmRaceEngine().abortRace(); // Do cleanup to get back correct setup files
	LegacyMenu::self().quit();
}

// "No" highlighted: a stray press of a pad's A does not quit.
static void
onActivate(void * /* dummy */)
{
	GfuiFocusSet(MenuHandle, NoButtonId);
}

/*
 * Function
 *	ExitMenuInit
 *
 * Description
 *	init the exit menus
 *
 * Parameters
 *	prevMenu : Handle of the menu to activate when cancelling the exit action.
 *
 * Return
 *	The menu handle
 *
 * Remarks
 *
 */

void* ExitMenuInit(void *prevMenu)
{
    if (MenuHandle) {
		GfuiScreenRelease(MenuHandle);
    }

    MenuHandle = GfuiScreenCreate(NULL, NULL, onActivate, NULL, (tfuiCallback)NULL, 1);

    void *param = GfuiMenuLoad("exitmenu.xml");

    GfuiMenuCreateStaticControls(MenuHandle, param);
    GfuiMenuCreateButtonControl(MenuHandle, param, "yesquit", NULL, onAcceptExit);
    NoButtonId = GfuiMenuCreateButtonControl(MenuHandle, param, "nobacktogame", prevMenu, GfuiScreenActivate);

    GfParmReleaseHandle(param);

    GfuiMenuDefaultKeysAdd(MenuHandle);
    GfuiAddKey(MenuHandle, GFUIK_ESCAPE, "No, back to the game", prevMenu, GfuiScreenActivate, NULL);

    return MenuHandle;
}

/***************************************************************************

    file        : guikeyboard.cpp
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
    The on-screen keyboard: text entry with only a game pad (D-pad to a key,
    A to type it, B to cancel). It is one screen, made once from the
    templates of keyboardmenu.xml, shown over the screen that asks for text
    (GfuiTextEntry), which a pad's A on any text box does (guiobject.cpp).
    A pad's X deletes the last character. The real keyboard types into it
    too (Enter: OK, Escape: Cancel).
*/

#include <cctype>
#include <cstring>
#include <string>
#include <vector>

#include "tgfclient.h"


static const char* const KeyRows[] =
    { "1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.-", "_@:/+*#!?&" };
static const int NKeyRows = sizeof(KeyRows) / sizeof(KeyRows[0]);
static const int KeyX0 = 90, KeyDX = 46, KeyY0 = 296, KeyDY = 38;

static void* ScrHandle = 0;
static int TextLabelId, ErrorLabelId, TitleLabelId, CapsButtonId, OkButtonId, FirstLetterId;
static std::vector<int> VecLetterIds;
static std::vector<char> VecLetters;

// The current entry.
static void* PrevScreen = 0;
static std::string Text;
static size_t MaxLen = 0;
static bool Masked = false;
static bool Caps = false;
static void* UserData = 0;
static tfuiTextDoneCallback OnDone = 0;
static tfuiTextCheckCallback OnCheck = 0;


static void show(const char* pszError = "")
{
    std::string strShown = Masked ? std::string(Text.size(), '*') : Text;
    strShown += '_';
    GfuiLabelSetText(ScrHandle, TextLabelId, strShown.c_str());
    GfuiLabelSetText(ScrHandle, ErrorLabelId, pszError ? pszError : "");

    for (size_t i = 0; i < VecLetterIds.size(); i++)
    {
        const char sz[2] = { (char)(Caps ? toupper(VecLetters[i]) : VecLetters[i]), 0 };
        GfuiButtonSetText(ScrHandle, VecLetterIds[i], sz);
    }
    GfuiButtonSetText(ScrHandle, CapsButtonId, Caps ? "abc" : "ABC");
}

static void type(char c)
{
    if (MaxLen > 0 && Text.size() >= MaxLen)
        return show("The text is full");

    Text += c;

    // A capital first (if Caps was on), small letters after.
    if (Caps && isalpha((unsigned char)c) && Text.size() == 1)
        Caps = false;

    show();
}

static void onKey(void* pChar)
{
    char c = (char)(long)pChar;
    if (Caps && isalpha((unsigned char)c))
        c = (char)toupper((unsigned char)c);
    type(c);
}

static void onSpace(void*)
{
    type(' ');
}

static void onBackspace(void*)
{
    if (!Text.empty())
        Text.erase(Text.size() - 1);
    show();
}

static void onClear(void*)
{
    Text.clear();
    show();
}

static void onCaps(void*)
{
    Caps = !Caps;
    show();
}

static void onCancel(void*)
{
    OnDone = 0;
    OnCheck = 0;
    GfuiScreenActivate(PrevScreen);
}

static void onOk(void*)
{
    if (OnCheck)
    {
        const char* pszError = OnCheck(Text.c_str(), UserData);
        if (pszError && *pszError)
            return show(pszError);
    }

    // Back to the screen that asked, then give it the text.
    const std::string strText = Text;
    tfuiTextDoneCallback onDone = OnDone;
    void* userData = UserData;
    OnDone = 0;
    OnCheck = 0;
    GfuiScreenActivate(PrevScreen);
    if (onDone)
        onDone(strText.c_str(), userData);
}

// The real keyboard.
static int onKeyboard(int key, int modifier, int state)
{
    if (modifier & (GFUIM_CTRL | GFUIM_ALT))
        return 0;

    if (key == GFUIK_BACKSPACE || key == GFUIK_RETURN || key == SDLK_KP_ENTER
        || (key >= ' ' && key < 127))
    {
        if (state == GFUI_KEY_DOWN)
        {
            if (key == GFUIK_BACKSPACE)
                onBackspace(0);
            else if (key == GFUIK_RETURN || key == SDLK_KP_ENTER)
                onOk(0);
            else
                type((char)key);
        }
        return 1;
    }

    return 0;
}

static int addKey(void* hparm, const char* pszTemplate, const char* pszText, int x, int y,
                  void* userData, tfuiCallback onPush)
{
    return GfuiMenuCreateTextButtonControl(ScrHandle, hparm, pszTemplate, userData, onPush,
                                           NULL, (tfuiCallback)NULL, (tfuiCallback)NULL,
                                           true, pszText, "", x, y);
}

static void createScreen()
{
    ScrHandle = GfuiScreenCreate(NULL, NULL, (tfuiCallback)NULL, NULL, (tfuiCallback)NULL, 1);

    void* hparm = GfuiMenuLoad("keyboardmenu.xml");
    GfuiMenuCreateStaticControls(ScrHandle, hparm);

    TitleLabelId = GfuiMenuCreateLabelControl(ScrHandle, hparm, "Title");
    TextLabelId = GfuiMenuCreateLabelControl(ScrHandle, hparm, "Text");
    ErrorLabelId = GfuiMenuCreateLabelControl(ScrHandle, hparm, "Error");

    for (int nRow = 0; nRow < NKeyRows; nRow++)
    {
        for (int i = 0; KeyRows[nRow][i]; i++)
        {
            const char c = KeyRows[nRow][i];
            const char sz[2] = { c, 0 };
            const int nId = addKey(hparm, "Key", sz, KeyX0 + i * KeyDX, KeyY0 - nRow * KeyDY,
                                   (void*)(long)c, onKey);
            if (isalpha((unsigned char)c))
            {
                if (VecLetterIds.empty())
                    FirstLetterId = nId;
                VecLetterIds.push_back(nId);
                VecLetters.push_back(c);
            }
        }
    }

    const int y = KeyY0 - NKeyRows * KeyDY - 8;
    CapsButtonId = addKey(hparm, "WideKey", "ABC", KeyX0, y, NULL, onCaps);
    addKey(hparm, "SpaceKey", "Space", KeyX0 + 102, y, NULL, onSpace);
    addKey(hparm, "WideKey", "Delete", KeyX0 + 296, y, NULL, onBackspace);
    addKey(hparm, "WideKey", "Clear", KeyX0 + 398, y, NULL, onClear);

    GfuiMenuCreateButtonControl(ScrHandle, hparm, "CancelButton", NULL, onCancel);
    OkButtonId = GfuiMenuCreateButtonControl(ScrHandle, hparm, "OkButton", NULL, onOk);

    GfParmReleaseHandle(hparm);

    GfuiMenuDefaultKeysAdd(ScrHandle);
    GfuiAddKey(ScrHandle, GFUIK_ESCAPE, "Cancel", NULL, onCancel, NULL);
    GfuiAddKey(ScrHandle, GFUIK_PAD_X, "Delete (a pad's X)", NULL, onBackspace, NULL);
    GfuiKeyEventRegister(ScrHandle, onKeyboard);
}

void GfuiTextEntry(const char* title, const char* text, int maxLen, bool masked,
                   void* userData, tfuiTextDoneCallback onDone, tfuiTextCheckCallback onCheck)
{
    if (!ScrHandle)
        createScreen();

    PrevScreen = GfuiGetScreen();
    Text = text ? text : "";
    MaxLen = maxLen > 0 ? (size_t)maxLen : 0;
    if (MaxLen > 0 && Text.size() > MaxLen)
        Text.erase(MaxLen);
    Masked = masked;
    Caps = Text.empty();
    UserData = userData;
    OnDone = onDone;
    OnCheck = onCheck;

    GfuiLabelSetText(ScrHandle, TitleLabelId, title && *title ? title : "Enter text");
    GfuiScreenActivate(ScrHandle);
    GfuiFocusSet(ScrHandle, Text.empty() ? FirstLetterId : OkButtonId);
    show();
}

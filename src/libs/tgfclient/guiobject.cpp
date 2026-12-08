/***************************************************************************
                                guiobject.cpp
                             -------------------
    created              : Fri Aug 13 22:25:06 CEST 1999
    copyright            : (C) 1999 by Eric Espie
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


#include <cstring>
#include <string>

#include <portability.h> // snprintf

#include "tgfclient.h"
#include "gui.h"
#include "guimenusfx.h"

#include <cstdlib> // strtol


// Mouse cursor graphic properties.
static int NMouseCursorXOffset = 0;
static int NMouseCursorYOffset = 0;
static int NMouseCursorHeight = 20;
static int NMouseCursorWidth = 20;
static GLuint NMouseCursorTexture = 0;


void
gfuiInitObject(void)
{
	//Read mouse pointer settings
	char buf[1024];
	void *param = GfParmReadFileLocal(GFSCR_CONF_FILE, GFPARM_RMODE_STD | GFPARM_RMODE_CREAT);

	NMouseCursorXOffset =
		(int)GfParmGetNum(param, GFSCR_SECT_MOUSECURSOR, GFSCR_ATT_XOFFSET, (char*)NULL, 0.0);
	NMouseCursorYOffset =
		(int)GfParmGetNum(param, GFSCR_SECT_MOUSECURSOR, GFSCR_ATT_YOFFSET, (char*)NULL, 0.0);
	NMouseCursorHeight =
		(int)GfParmGetNum(param, GFSCR_SECT_MOUSECURSOR, GFSCR_ATT_HEIGHT, (char*)NULL, 20.0);
	NMouseCursorWidth =
		(int)GfParmGetNum(param, GFSCR_SECT_MOUSECURSOR, GFSCR_ATT_WIDTH, (char*)NULL, 20.0);

	const char* pszImageFile =
		GfParmGetStr(param, GFSCR_SECT_MOUSECURSOR, GFSCR_ATT_IMAGEFILE, "data/img/mouse.png");
	snprintf(buf, sizeof(buf), "%s%s", GfDataDir(), pszImageFile);
	NMouseCursorTexture = GfTexReadTexture(buf);

	GfParmReleaseHandle(param);
}

void
gfuiDrawString(int x, int y, GfuiFontClass *font, const char *string)
{
    glEnable(GL_TEXTURE_2D);
    glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.1) ;
    font->drawString(x, y, string);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_TEXTURE_2D);
}

void GfuiDrawString(const char *text, float *fgColor, int font,
					int x, int y, int width, int hAlign)
{
	glEnable(GL_TEXTURE_2D);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1) ;
	glColor4fv(fgColor);
	switch(hAlign & GFUI_ALIGN_HMASK) {
		case GFUI_ALIGN_HL:
			gfuiFont[font]->drawString(x, y, text);
			break;
		case GFUI_ALIGN_HC:
			gfuiFont[font]->drawString(x + (width - gfuiFont[font]->getWidth(text)) / 2, y, text);
			break;
		case GFUI_ALIGN_HR:
			gfuiFont[font]->drawString(x + width - gfuiFont[font]->getWidth(text), y, text);
			break;
	}
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_TEXTURE_2D);
}

int GfuiFontHeight(int font)
{
    return gfuiFont[font]->getHeight();
}

int GfuiFontWidth(int font, const char *text)
{
    return gfuiFont[font]->getWidth(text);
}

void
GfuiDrawCursor()
{
	const int xmin = NMouseCursorXOffset + GfuiMouse.X;
	const int ymin = NMouseCursorYOffset + GfuiMouse.Y;
	const int xmax = xmin + NMouseCursorWidth;
	const int ymax = ymin - NMouseCursorHeight;

	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	//set color to mix with image
	glColor3f(1.0,1.0,1.0);

	glEnable(GL_BLEND);
	glEnable(GL_TEXTURE_2D);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glBindTexture(GL_TEXTURE_2D, NMouseCursorTexture);
	glBegin(GL_QUADS);

	glTexCoord2f(0.0, 1.0);
	glVertex2i(xmin, ymin);

	glTexCoord2f(0.0, 0.0);
	glVertex2i(xmin, ymax);

	glTexCoord2f(1.0, 0.0);
	glVertex2i(xmax, ymax);

	glTexCoord2f(1.0, 1.0);
	glVertex2i(xmax, ymin);

	glEnd();

	glDisable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void
GfuiDraw(tGfuiObject *obj)
{
    if (obj->visible) {
	switch (obj->widget){
	case GFUI_LABEL:
	    gfuiDrawLabel(obj);
	    break;

	case GFUI_BUTTON:
	    gfuiDrawButton(obj);
	    break;

	case GFUI_GRBUTTON:
	    gfuiDrawGrButton(obj);
	    break;

	case GFUI_SCROLLIST:
	    gfuiDrawScrollist(obj);
	    break;

	case GFUI_EDITBOX:
	    gfuiDrawEditbox(obj);
	    break;

	case GFUI_IMAGE:
	    gfuiDrawImage(obj);
	    break;

	case GFUI_COMBOBOX:
		gfuiDrawCombobox(obj);
		break;

	case GFUI_CHECKBOX:
		gfuiDrawCheckbox(obj);
		break;

	case GFUI_PROGRESSBAR:
		gfuiDrawProgressbar(obj);
		break;
	}
    }
}


static int
gfuiMouseIn(tGfuiObject *obj)
{
    return (GfuiMouse.X >= obj->xmin && GfuiMouse.X <= obj->xmax
			&& GfuiMouse.Y >= obj->ymin && GfuiMouse.Y <= obj->ymax) ? 1 : 0;
}

/** Remove the focus on the current element.
    @ingroup	gui
*/
void
GfuiUnSelectCurrent(void)
{
    tGfuiButton		*button;
    tGfuiEditbox	*editbox;
    tGfuiGrButton	*grbutton;
    tGfuiLabel		*label;
    tGfuiCombobox	*combobox;
    tGfuiObject		*obj;

    obj = GfuiScreen->hasFocus;
    if (obj == NULL) {
	return;
    }
    GfuiScreen->hasFocus = (tGfuiObject*)NULL;
    obj->focus = 0;
    switch (obj->widget) {
    case GFUI_BUTTON:
	button = &(obj->u.button);
	button->state = GFUI_BTN_RELEASED;
	if (button->onFocusLost != NULL) {
	    button->onFocusLost(button->userDataOnFocus);
	}
	break;
    case GFUI_GRBUTTON:
	grbutton = &(obj->u.grbutton);
	grbutton->state = GFUI_BTN_RELEASED;
	if (grbutton->onFocusLost != NULL) {
	    grbutton->onFocusLost(grbutton->userDataOnFocus);
	}
	break;
    case GFUI_EDITBOX:
	editbox = &(obj->u.editbox);
	editbox->state = GFUI_BTN_RELEASED;
	if (editbox->onFocusLost != NULL) {
	    editbox->onFocusLost(editbox->userDataOnFocus);
	}
	break;
	case GFUI_LABEL:
	label = &(obj->u.label);
	if (label->onFocusLost != NULL) {
		label->onFocusLost(label->userDataOnFocus);
	}
	break;
	case GFUI_COMBOBOX:
	combobox = &(obj->u.combobox);
	if (combobox->onFocusLost != NULL) {
		combobox->onFocusLost(combobox->userDataOnFocus);
	}
	break;
    }
}

static void
gfuiLoseFocus(tGfuiObject *obj)
{
    GfuiScreen->hasFocus = (tGfuiObject*)NULL;
    obj->focus = 0;

    switch (obj->widget)
	{
		case GFUI_BUTTON:
		{
			tGfuiButton* button = &(obj->u.button);
			button->state = GFUI_BTN_RELEASED;
			if (button->onFocusLost)
				button->onFocusLost(button->userDataOnFocus);
		}
		break;

		case GFUI_GRBUTTON:
		{
			tGfuiGrButton* grbutton = &(obj->u.grbutton);
			grbutton->state = GFUI_BTN_RELEASED;
			if (grbutton->onFocusLost)
				grbutton->onFocusLost(grbutton->userDataOnFocus);
		}
		break;

		case GFUI_EDITBOX:
		{
			tGfuiEditbox* editbox = &(obj->u.editbox);
			editbox->state = GFUI_BTN_RELEASED;
			if (editbox->onFocusLost)
				editbox->onFocusLost(editbox->userDataOnFocus);
		}
		break;

		case GFUI_PROGRESSBAR:
		{
			tGfuiProgressbar* progress = &(obj->u.progressbar);
			if (progress->onFocusLost)
				progress->onFocusLost(progress->userDataOnFocus);
		}
		break;

		case GFUI_LABEL:
		{
			tGfuiLabel* label = &(obj->u.label);
			if (label->onFocusLost)
				label->onFocusLost(label->userDataOnFocus);
		}
		break;

 		case GFUI_COMBOBOX:
		{
			tGfuiCombobox* combo = &(obj->u.combobox);
			if (combo->onFocusLost)
				combo->onFocusLost(combo->userDataOnFocus);
		}
		break;
   }
}

static void
gfuiSetFocus(tGfuiObject *obj)
{
    if (GfuiScreen->hasFocus)
		gfuiLoseFocus(GfuiScreen->hasFocus);

    GfuiScreen->hasFocus = obj;
    obj->focus = 1;

    switch (obj->widget)
	{
		case GFUI_BUTTON:
		{
			tGfuiButton* button = &(obj->u.button);
			if (button->onFocus)
				button->onFocus(button->userDataOnFocus);
			playMenuSfx(SFX_FOCUS);
		}
		break;

		case GFUI_GRBUTTON:
		{
			tGfuiGrButton* grbutton = &(obj->u.grbutton);
			if (grbutton->onFocus)
				grbutton->onFocus(grbutton->userDataOnFocus);
			playMenuSfx(SFX_FOCUS);
		}
		break;

		case GFUI_EDITBOX:
		{
			tGfuiEditbox* editbox = &(obj->u.editbox);
			if (editbox->onFocus)
				editbox->onFocus(editbox->userDataOnFocus);
			playMenuSfx(SFX_FOCUS);
		}
		break;

		case GFUI_PROGRESSBAR:
		{
			tGfuiProgressbar* progress = &(obj->u.progressbar);
			if (progress->onFocus)
				progress->onFocus(progress->userDataOnFocus);
			playMenuSfx(SFX_FOCUS);
		}
		break;

		case GFUI_LABEL:
		{
			tGfuiLabel* label = &(obj->u.label);
			if (label->onFocus)
				label->onFocus(label->userDataOnFocus);
			//playMenuSfx(SFX_FOCUS);
		}
		break;

		case GFUI_COMBOBOX:
		{
			tGfuiCombobox* combo = &(obj->u.combobox);
			if (combo->onFocus)
				combo->onFocus(combo->userDataOnFocus);
			playMenuSfx(SFX_FOCUS);
		}
		break;
    }
}

void
gfuiUpdateFocus(void)
{
    tGfuiObject *curObject;

    curObject = GfuiScreen->hasFocus;
    if (curObject != NULL) {
	if (gfuiMouseIn(curObject)) {
	    return; /* focus has not changed */
	}
	if (curObject->focusMode != GFUI_FOCUS_MOUSE_CLICK) {
	    gfuiLoseFocus(GfuiScreen->hasFocus);
	    GfuiScreen->hasFocus = (tGfuiObject*)NULL;
	}
    }

    /* Search for a new focused object */
    curObject = GfuiScreen->objects;
    if (curObject != NULL) {
	do {
	    curObject = curObject->next;
	    if ((curObject->visible == 0) ||
		(curObject->focusMode == GFUI_FOCUS_NONE) ||
		((curObject->focusMode == GFUI_FOCUS_MOUSE_CLICK) && (GfuiScreen->mouse == 0))) {
		continue;
	    }
	    if (gfuiMouseIn(curObject)) {
		gfuiSetFocus(curObject);
		break;
	    }
	} while (curObject != GfuiScreen->objects);
    }
}

void
gfuiSelectNext(void * /* dummy */)
{
    tGfuiObject *startObject;
    tGfuiObject *curObject;

    startObject = GfuiScreen->hasFocus;
    if (startObject == NULL) {
	startObject = GfuiScreen->objects;
    }
    if (startObject == NULL) {
	return;
    }
    curObject = startObject;
    do {
	switch (curObject->widget) {
	case GFUI_SCROLLIST:
	    gfuiScrollListNextElt(curObject);
	    break;

	default:
	    curObject = curObject->next;
	    if ((curObject->focusMode != GFUI_FOCUS_NONE) &&
		(curObject->state != GFUI_DISABLE) &&
		(curObject->visible)) {
		gfuiSetFocus(curObject);
		return;
	    }
	    break;
	}
    } while (curObject != startObject);
}

void
gfuiSelectPrev(void * /* dummy */)
{
    tGfuiObject *startObject;
    tGfuiObject *curObject;

    startObject = GfuiScreen->hasFocus;
    if (startObject == NULL) {
	startObject = GfuiScreen->objects;
	if (startObject == NULL) {
	    return;
	}
	startObject = startObject->next;
    }
    curObject = startObject;
    do {
	switch (curObject->widget) {
	case GFUI_SCROLLIST:
	    gfuiScrollListPrevElt(curObject);
	    break;

	default:
	    curObject = curObject->prev;
	    if ((curObject->focusMode != GFUI_FOCUS_NONE) &&
		(curObject->state != GFUI_DISABLE) &&
		(curObject->visible)) {
		gfuiSetFocus(curObject);
		return;
	    }
	    break;
	}
    } while (curObject != startObject);
}

void
gfuiSelectId(void *scr, int id)
{
    tGfuiObject *curObject;
    tGfuiScreen	*screen = (tGfuiScreen*)scr;

    curObject = screen->objects;
    if (curObject != NULL) {
	do {
	    curObject = curObject->next;
	    if (curObject->id == id) {
		gfuiSetFocus(curObject);
		break;
	    }
	} while (curObject != screen->objects);
    }
}

/** Set/unset the visibility attribute of an object.
    @param	scr	Screen
    @param	id	Object id
    @param	visible	GFUI_VISIBLE or GFUI_INVISIBLE
    @return	<tt>0 ... </tt>Ok
		<br><tt>-1 .. </tt>Error
    @ingroup	gui
 */
int
GfuiVisibilitySet(void *scr, int id, int visible)
{
    tGfuiObject *curObject;

    curObject = gfuiGetObject(scr, id);
    if (curObject == NULL) {
	return -1;
    }
    switch(visible) {
    case GFUI_VISIBLE:
	curObject->visible = GFUI_VISIBLE;
	break;
    case GFUI_INVISIBLE:
	curObject->visible = GFUI_INVISIBLE;
	curObject->focus = 0;
	break;
    default:
	return -1;
    }
    return 0;
}

/** Enable / Disable an object
    @param	scr	Screen
    @param	id	Object id
    @param	flag	GFUI_ENABLE or GFUI_DISABLE
    @return	<tt>0 ... </tt>Ok
		<br><tt>-1 .. </tt>Error
    @ingroup	gui
 */
int
GfuiEnable(void *scr, int id, int flag)
{
    tGfuiObject *curObject;

    curObject = gfuiGetObject(scr, id);
    if (!curObject)
		return -1;

    switch(flag)
	{
		case GFUI_ENABLE:
			curObject->state = GFUI_ENABLE;
			break;
		case GFUI_DISABLE:
			curObject->state = GFUI_DISABLE;
			break;
		default:
			return -1;
    }

	switch (curObject->widget)
	{
		case GFUI_BUTTON:
			if (curObject->state == GFUI_DISABLE)
				curObject->u.button.state = GFUI_BTN_DISABLE;
			else
				curObject->u.button.state = GFUI_BTN_RELEASED;
			break;

		case GFUI_CHECKBOX:
		{
			const tGfuiCheckbox *checkbox = &curObject->u.checkbox;

			GfuiEnable(scr, checkbox->checkId, curObject->state);
			GfuiEnable(scr, checkbox->uncheckId, curObject->state);
		}
			break;

		default:
			break;
	}

    return 0;
}

void
gfuiMouseAction(int action)
{
    tGfuiObject *curObject;

    curObject = GfuiScreen->hasFocus;
    if (curObject != NULL) {
	switch (curObject->widget) {
	case GFUI_BUTTON:
	    gfuiButtonAction(action);
		if(action)
			playMenuSfx(SFX_CLICK);
		break;
	case GFUI_GRBUTTON:
		gfuiGrButtonAction(action);
		if(action)
			playMenuSfx(SFX_CLICK);
		break;
	case GFUI_SCROLLIST:
		gfuiScrollListAction(action);
		if(action)
			playMenuSfx(SFX_CLICK);
		break;
	case GFUI_EDITBOX:
		gfuiEditboxAction(action);
		if(action)
			playMenuSfx(SFX_CLICK);
		break;
	case GFUI_COMBOBOX:
		gfuiComboboxAction(action);
		if(action)
			playMenuSfx(SFX_CLICK);
	    break;
	}
    }
}

// A text box holding a number ("12", "1:30:00" or "---" for none), which
// a pad's left / right can step (it cannot type).
static bool
gfuiPadIsNumberBox(const tGfuiObject *obj)
{
    if (obj->widget != GFUI_EDITBOX)
	return false;
    const char *text = obj->u.editbox.label.text;
    if (text == NULL)
	return false;
    for (; *text; text++)
	if (!((*text >= '0' && *text <= '9') || *text == ':' || *text == '-' || *text == ' '
	      || *text == '.'))
	    return false;
    return true;
}

// Step a number box by one (hh:mm:ss by one minute), as if typed, and let
// the screen take the new value (its "focus lost" callback reads it).
static void
gfuiPadStepNumberBox(tGfuiObject *obj, int dir)
{
    tGfuiEditbox *edit = &obj->u.editbox;
    const char *text = edit->label.text;
    char buf[32];

    if (strchr(text, ':')) {
	long secs = 0, part = 0;
	for (const char *c = text; ; c++) {
	    if (*c >= '0' && *c <= '9')
		part = part * 10 + (*c - '0');
	    else if (*c == ':' || *c == ' ') {
		secs = secs * 60 + part;
		part = 0;
		if (*c == ' ')
		    break;
	    }
	}
	secs += 60L * dir;
	if (secs < 0)
	    secs = 0;
	snprintf(buf, sizeof(buf), "%ld:%02ld:%02ld", secs / 3600, secs / 60 % 60, secs % 60);
    } else if (strchr(text, '.')) {
	// "0.600": the next-to-last decimal (0.01), keeping the decimals.
	const int decimals = (int)strlen(strchr(text, '.') + 1);
	double step = 1.0;
	for (int i = 1; i < decimals; i++)
	    step /= 10.0;
	double val = strtod(text, NULL) + dir * step;
	if (val < 0.0)
	    val = 0.0;
	snprintf(buf, sizeof(buf), "%.*f", decimals, val);
    } else {
	long val = strtol(text, NULL, 10) + dir; // "---" is 0
	if (val < 0)
	    val = 0;
	snprintf(buf, sizeof(buf), "%ld", val);
    }
    const bool wasTime = strchr(text, ':') != NULL;
    GfuiEditboxSetString(GfuiScreen, obj->id, buf);
    if (edit->onFocusLost)
	edit->onFocusLost(edit->userDataOnFocus);
    // An empty ("---") box the screen turned into hh:mm:ss is a duration:
    // its first step is a minute too.
    if (!wasTime && edit->label.text && strchr(edit->label.text, ':')) {
	snprintf(buf, sizeof(buf), "0:%02d:00", dir > 0 ? 1 : 0);
	GfuiEditboxSetString(GfuiScreen, obj->id, buf);
	if (edit->onFocusLost)
	    edit->onFocusLost(edit->userDataOnFocus);
    }
    playMenuSfx(SFX_CLICK);
}

// The text box the on-screen keyboard types for (a pad's A on it).
static void *PadEditScreen = NULL;
static int PadEditId = -1;

static void
gfuiPadEditDone(const char *text, void * /* userData */)
{
    // Back on the text box's screen: as if typed there, and the screen
    // takes the new text (its "focus lost" call-back reads it).
    tGfuiObject *obj = gfuiGetObject(PadEditScreen, PadEditId);
    if (obj == NULL || obj->widget != GFUI_EDITBOX)
	return;
    GfuiEditboxSetString(PadEditScreen, PadEditId, text);
    GfuiFocusSet(PadEditScreen, PadEditId);
    if (obj->u.editbox.onFocusLost)
	obj->u.editbox.onFocusLost(obj->u.editbox.userDataOnFocus);
}

static void
gfuiPadEditText(tGfuiObject *obj)
{
    PadEditScreen = GfuiScreen;
    PadEditId = obj->id;
    const tGfuiLabel *label = &obj->u.editbox.label;
    GfuiTextEntry("Enter text", label->text, label->maxlen, label->masked,
		  NULL, gfuiPadEditDone);
}

// Can a game pad's D-pad move the highlight to this object?
static bool
gfuiPadCanFocus(const tGfuiObject *obj)
{
    // Any text box: A opens the on-screen keyboard for it.
    if (obj->visible && obj->state != GFUI_DISABLE && obj->widget == GFUI_EDITBOX
	&& obj->xmax > obj->xmin && obj->ymax > obj->ymin)
	return true;
    return obj->visible && obj->state != GFUI_DISABLE
	&& obj->focusMode == GFUI_FOCUS_MOUSE_MOVE
	&& obj->xmax > obj->xmin && obj->ymax > obj->ymin
	&& !gfuiIsScrollBarArrow(obj)
	// Only what shows a highlight and does something: not the labels and
	// progress bars that take the focus for a tooltip.
	&& (obj->widget == GFUI_BUTTON || obj->widget == GFUI_GRBUTTON
	    || obj->widget == GFUI_COMBOBOX || obj->widget == GFUI_SCROLLIST)
	&& !(obj->widget == GFUI_SCROLLIST && obj->u.scrollist.nbElts <= 0);
}

/* Move the highlight to the nearest control in a direction, by position on
   the screen (the objects' creation order, which Tab and the arrow keys
   follow, often jumps around the screen). Menu coordinates: y goes up. */
static void
gfuiPadMove(tGfuiObject *cur, int action)
{
    tGfuiObject *first = GfuiScreen->objects;
    if (first == NULL)
	return;
    if (cur == NULL || !gfuiPadCanFocus(cur)) {
	// Nothing a pad can use has the highlight (a screen may start on a
	// label or a scroll arrow): start at the top left one.
	tGfuiObject *best = NULL, *obj = first;
	do {
	    obj = obj->next;
	    if (gfuiPadCanFocus(obj)
		&& (best == NULL || obj->ymax > best->ymax
		    || (obj->ymax == best->ymax && obj->xmin < best->xmin)))
		best = obj;
	} while (obj != first);
	if (best) {
	    gfuiSetFocus(best);
	    if (best->widget == GFUI_SCROLLIST && best->u.scrollist.selectedElt < 0)
		gfuiScrollListNextElt(best);
	}
	return;
    }

    const int dx = action == GFUI_PAD_RIGHT ? 1 : action == GFUI_PAD_LEFT ? -1 : 0;
    const int dy = action == GFUI_PAD_UP ? 1 : action == GFUI_PAD_DOWN ? -1 : 0;
    const int cx = (cur->xmin + cur->xmax) / 2, cy = (cur->ymin + cur->ymax) / 2;

    tGfuiObject *best = NULL;
    long bestScore = 0;
    tGfuiObject *obj = first;
    do {
	obj = obj->next;
	if (obj == cur || !gfuiPadCanFocus(obj))
	    continue;
	const int ox = (obj->xmin + obj->xmax) / 2, oy = (obj->ymin + obj->ymax) / 2;
	// Ahead in that direction (centre beyond ours), and how far.
	const int ahead = dx ? (ox - cx) * dx : (oy - cy) * dy;
	if (ahead <= 2)
	    continue;
	int gap = dx ? (dx > 0 ? obj->xmin - cur->xmax : cur->xmin - obj->xmax)
		     : (dy > 0 ? obj->ymin - cur->ymax : cur->ymin - obj->ymax);
	if (gap < 0)
	    gap = 0;
	// Off to the side: none if the two overlap across the direction.
	int side = dx ? (obj->ymin > cur->ymax ? obj->ymin - cur->ymax
			 : cur->ymin > obj->ymax ? cur->ymin - obj->ymax : 0)
		      : (obj->xmin > cur->xmax ? obj->xmin - cur->xmax
			 : cur->xmin > obj->xmax ? cur->xmin - obj->xmax : 0);
	const long score = (long)gap + 3L * side;
	if (best == NULL || score < bestScore) {
	    best = obj;
	    bestScore = score;
	}
    } while (obj != first);

    if (best) {
	gfuiSetFocus(best);
	// A list shows no highlight of its own: show its first entry chosen.
	if (best->widget == GFUI_SCROLLIST && best->u.scrollist.selectedElt < 0)
	    gfuiScrollListNextElt(best);
    }
}

/* A value selector built from two arrow buttons with a label between them
   (most option screens): the arrow on the given side (dir -1 left, +1 right)
   of the selector the arrow cur belongs to, or NULL if cur is not one. */
static tGfuiObject *
gfuiPadSelectorArrow(tGfuiObject *cur, int dir)
{
    if (cur == NULL || cur->widget != GFUI_GRBUTTON || cur->xmax - cur->xmin > 60)
	return NULL;
    const int cx = (cur->xmin + cur->xmax) / 2, cy = (cur->ymin + cur->ymax) / 2;
    tGfuiObject *first = GfuiScreen->objects, *obj = first;
    tGfuiObject *other = NULL;
    do { // the nearest small arrow button on the same row
	obj = obj->next;
	if (obj == cur || obj->widget != GFUI_GRBUTTON || !obj->visible
	    || obj->xmax - obj->xmin > 60 || obj->ymin > cy || obj->ymax < cy
	    || gfuiIsScrollBarArrow(obj))
	    continue;
	const int ox = (obj->xmin + obj->xmax) / 2;
	if (ox == cx)
	    continue; // a checkbox's other state, on the same spot
	if (other == NULL || abs(ox - cx) < abs((other->xmin + other->xmax) / 2 - cx))
	    other = obj;
    } while (obj != first);
    if (other == NULL)
	return NULL;
    const int ox = (other->xmin + other->xmax) / 2;
    const int lo = cx < ox ? cx : ox, hi = cx < ox ? ox : cx;
    bool label = false; // with the value shown between them
    obj = first;
    do {
	obj = obj->next;
	if (obj->widget == GFUI_LABEL && obj->visible
	    && (obj->xmin + obj->xmax) / 2 > lo && (obj->xmin + obj->xmax) / 2 < hi
	    && obj->ymin <= cy && obj->ymax >= cy)
	    label = true;
    } while (obj != first && !label);
    if (!label)
	return NULL;
    return (dir < 0) == (cx < ox) ? cur : other;
}

/** A game pad on the highlighted control (a pad has no mouse to click where
    it likes, and most screens bind Enter to one action of their own, such
    as "Accept"):
    press = click a highlighted button or checkbox;
    D-pad = move the highlight to the nearest control that way; a value
    selector (combobox) takes left / right itself, a list up / down until
    its first / last entry.
    @return	true if done, false to send the key as usual.
*/
bool
gfuiPadAction(int action)
{
    if (GfuiScreen == NULL || GfuiScreen->objects == NULL)
	return false;
    tGfuiObject *obj = GfuiScreen->hasFocus;

    if (action == GFUI_PAD_PRESS) {
	if (obj && obj->state != GFUI_DISABLE
	    && (obj->widget == GFUI_BUTTON || obj->widget == GFUI_GRBUTTON)) {
	    gfuiMouseAction(2);
	    return true;
	}
	if (obj && obj->widget == GFUI_COMBOBOX)
	    action = GFUI_PAD_RIGHT; // A steps a value selector too
	else if (obj && obj->widget == GFUI_EDITBOX) {
	    if (obj->state != GFUI_DISABLE)
		gfuiPadEditText(obj);
	    return true;
	}
	else if (obj && obj->widget == GFUI_SCROLLIST)
	    return true; // not the screen's Enter ("Next" ...) by surprise
	else
	    return false; // Enter: the screen's own action
    }

    if (obj && obj->state != GFUI_DISABLE && gfuiPadIsNumberBox(obj)
	&& (action == GFUI_PAD_LEFT || action == GFUI_PAD_RIGHT)) {
	gfuiPadStepNumberBox(obj, action == GFUI_PAD_RIGHT ? 1 : -1);
	return true;
    }

    if (obj && obj->state != GFUI_DISABLE && obj->widget == GFUI_COMBOBOX
	&& (action == GFUI_PAD_LEFT || action == GFUI_PAD_RIGHT)) {
	tGfuiGrButton *arrow = action == GFUI_PAD_LEFT
	    ? &obj->u.combobox.leftButton : &obj->u.combobox.rightButton;
	if (arrow->onPush) {
	    arrow->onPush(arrow->userDataOnPush);
	    playMenuSfx(SFX_CLICK);
	}
	return true;
    }

    // Left / right on a selector's arrow: step the value, as on a combobox.
    if (action == GFUI_PAD_LEFT || action == GFUI_PAD_RIGHT) {
	tGfuiObject *arrow = gfuiPadSelectorArrow(obj, action == GFUI_PAD_RIGHT ? 1 : -1);
	if (arrow) {
	    if (arrow != obj)
		gfuiSetFocus(arrow);
	    if (arrow->state != GFUI_DISABLE)
		gfuiMouseAction(2);
	    return true;
	}
    }

    if (obj && obj->widget == GFUI_SCROLLIST
	&& (action == GFUI_PAD_UP || action == GFUI_PAD_DOWN)) {
	tGfuiScrollList *list = &obj->u.scrollist;
	if (action == GFUI_PAD_DOWN && list->selectedElt < list->nbElts - 1) {
	    gfuiScrollListNextElt(obj);
	    return true;
	}
	if (action == GFUI_PAD_UP && list->selectedElt > 0) {
	    gfuiScrollListPrevElt(obj);
	    return true;
	}
    }

    gfuiPadMove(obj, action);
    return true;
}

void
gfuiMouseWheelAction(int x, int y, unsigned int direction)
{
	tGfuiObject *curObject;

	curObject = GfuiScreen->hasFocus;
	if (curObject != NULL) {
		switch (curObject->widget) {
		case GFUI_SCROLLIST:
			gfuiScrollListWheelAction(x, y, direction);
			break;
		}
	}
}

void
gfuiAddObject(tGfuiScreen *screen, tGfuiObject *object)
{
    if (screen->objects == NULL) {
	screen->objects = object;
	object->next = object;
	object->prev = object;
    } else {
	object->next = screen->objects->next;
	object->prev = screen->objects;
	screen->objects->next = object;
	object->next->prev = object;
	screen->objects = object;
    }
}

tGfuiObject *
gfuiGetObject(void *scr, int id)
{
    tGfuiObject *curObject;
    tGfuiScreen	*screen = (tGfuiScreen*)scr;

    curObject = screen->objects;
    if (curObject != NULL) {
	do {
	    curObject = curObject->next;
	    if (curObject->id == id) {
		return curObject;
	    }
	} while (curObject != screen->objects);
    }
    return (tGfuiObject *)NULL;
}

/** Give an object of the current screen the focus (the highlight that
    Enter / a pad's A acts on, and the arrow keys move).
    @ingroup	gui
    @param	scr	Screen (must be the current one)
    @param	id	Object id
    @return	0 Ok, -1 not the current screen or the object can't take it
		(unknown, hidden, disabled or not focusable).
*/
int
GfuiFocusSet(void *scr, int id)
{
    if (scr == NULL || scr != (void*)GfuiScreen)
	return -1;
    tGfuiObject *obj = gfuiGetObject(scr, id);
    if (obj == NULL || obj->focusMode == GFUI_FOCUS_NONE
	|| obj->state == GFUI_DISABLE || !obj->visible)
	return -1;
    if (obj != GfuiScreen->hasFocus)
	gfuiSetFocus(obj);
    return 0;
}

/** The object of a screen that has the focus.
    @ingroup	gui
    @param	scr	Screen
    @return	Its id, or -1 if none.
*/
int
GfuiFocusGet(void *scr)
{
    const tGfuiScreen *screen = (const tGfuiScreen*)scr;
    if (screen == NULL || screen->hasFocus == NULL)
	return -1;
    return screen->hasFocus->id;
}


void
gfuiReleaseObject(tGfuiObject *curObject)
{
    switch (curObject->widget){
    case GFUI_LABEL:
	gfuiReleaseLabel(curObject);
	break;

    case GFUI_BUTTON:
	gfuiReleaseButton(curObject);
	break;

    case GFUI_GRBUTTON:
	gfuiReleaseGrButton(curObject);
	break;

    case GFUI_SCROLLIST:
	gfuiReleaseScrollist(curObject);
	break;

    case GFUI_SCROLLBAR:
	gfuiReleaseScrollbar(curObject);
	break;

    case GFUI_EDITBOX:
	gfuiReleaseEditbox(curObject);
	break;

    case GFUI_IMAGE:
	gfuiReleaseImage(curObject);
	break;

    case GFUI_COMBOBOX:
	gfuiReleaseCombobox(curObject);
	break;

	case GFUI_CHECKBOX:
	gfuiReleaseCheckbox(curObject);
	break;

	case GFUI_PROGRESSBAR:
	gfuiReleaseProgressbar(curObject);
	break;

    }
}

#include <Mw/Milsko.h>

#include "../../external/stb_ds.h"

static void layout(MwWidget handle);
static void calc(MwWidget handle);

static int border_width(MwWidget handle) {
	return MwGetInteger(handle, MwNhasBorder) ? MwDefaultBorderWidth(handle) : 0;
}

static int wcreate(MwWidget handle) {
	MwText	   txt = malloc(sizeof(*txt));
	MwTextLine l;

	l.line	= MwStringDuplicate("");
	l.width = 0;

	txt->lines	= NULL;
	txt->width	= 0;
	txt->cursor.x	= 0;
	txt->cursor.y	= 0;
	txt->force_prop = 0;
	txt->result	= NULL;
	txt->line	= 0;
	txt->index	= 0;

	arrput(txt->lines, l);

	handle->internal = txt;

	MwSetDefault(handle);
	MwSetInteger(handle, MwNhasBorder, 0);
	MwSetInteger(handle, MwNinverted, 1);
	MwSetInteger(handle, MwNsingleLine, 0);

	MwLLSetCursor(handle->lowlevel, &MwCursorText, &MwCursorTextMask);

	return 0;
}

static void destroy(MwWidget handle) {
	MwText txt = handle->internal;
	int    i;

	for(i = 0; i < arrlen(txt->lines); i++) {
		free(txt->lines[i].line);
	}
	arrfree(txt->lines);

	free(handle->internal);
}

static void draw(MwWidget handle) {
	MwColor base = MwParseColor(handle, MwGetString(handle, MwNbackground));
	MwColor text = MwParseColor(handle, MwGetString(handle, MwNforeground));
	MwRect	r;
	int	i;
	MwText	txt = handle->internal;
	MwPoint p   = {0};
	MwRect	clip;
	int	th2;
	MwRect	cursor;
	int	bw = border_width(handle);

	MwGetClipFrame(handle, &clip);

	MwGetFrame(handle, &r);
	r.x = 0;
	r.y = 0;

	if(bw){
		/* r is modified by MwDrawWidgetBack, do not derive the text origin from it */
		MwDrawWidgetBack(handle, &r, base, MwGetInteger(handle, MwNinverted), MwDEFAULT);
	}else{
		MwDrawRect(handle, &r, base);
	}

	p.x = bw;
	p.y = bw;

	p.y += th2 = MwTextHeight(handle, NULL, "M") / 2;

	for(i = 0; i < arrlen(txt->lines); i++) {
		if(clip.y <= (p.y - th2) || (p.y + th2) <= (clip.y + clip.height)) {
			MwDrawText(handle, NULL, &p, txt->lines[i].line, MwALIGNMENT_BEGINNING, text);
		}
		p.y += MwTextHeight(handle, NULL, "M");
	}

	cursor.x      = txt->cursor.x + bw;
	cursor.y      = txt->cursor.y + bw;
	cursor.width  = 1;
	cursor.height = MwTextHeight(handle, NULL, "M");
	MwDrawRect(handle, &cursor, text);

	MwFreeColor(text);
	MwFreeColor(base);
}

static void layout(MwWidget handle) {
	MwRect r   = {0};
	MwText txt = handle->internal;
	int    bw  = border_width(handle);

	r.width	 = txt->width + bw * 2;
	r.height = MwTextHeight(handle, NULL, "M") * arrlen(txt->lines) + bw * 2;

	MwDispatchUserHandler(handle, MwNlayoutHandler, &r);
}

static void calc(MwWidget handle) {
	char*  text;
	char*  last;
	int    i;
	MwText txt = handle->internal;

	txt->line     = 0;
	txt->index    = 0;
	txt->cursor.x = 0;
	txt->cursor.y = 0;

	txt->force_prop = 1;
	text		= (char*)MwGetString(handle, MwNtext);
	last		= text;
	txt->force_prop = 0;

	txt->width = 0;
	for(i = 0; i < arrlen(txt->lines); i++) {
		free(txt->lines[i].line);
	}
	arrfree(txt->lines);

	while(1) {
		if(*text == '\n' || *text == 0) {
			int	   b = *text == 0;
			char*	   t = malloc(text - last + 1);
			MwTextLine l;

			memcpy(t, last, text - last);
			t[text - last] = 0;

			for(i = 0; t[i] != 0; i++) {
				if(t[i] == '\r') t[i] = 0;
			}

			l.line	= t;
			l.width = MwTextWidth(handle, NULL, t);

			if(txt->width < l.width) txt->width = l.width;

			arrput(txt->lines, l);

			if(b) break;
			last = ++text;
		} else {
			text++;
		}
	}
}

static void calc_width(MwWidget handle) {
	int    i;
	MwText txt = handle->internal;

	txt->width = 0;
	for(i = 0; i < arrlen(txt->lines); i++) {
		if(txt->width < txt->lines[i].width) txt->width = txt->lines[i].width;
	}
}

static void prop_change(MwWidget handle, const char* key) {
	if(strcmp(key, MwNtext) == 0) {
		calc(handle);
		layout(handle);
		MwForceRender(handle);
	}

	if(strcmp(key, MwNhasBorder) == 0 || strcmp(key, MwNinverted) == 0) {
		layout(handle);
		MwForceRender(handle);
	}
}

/* cursor.x is always MwTextWidth of the prefix before index */
static void update_cursor_x(MwWidget handle) {
	MwText txt = handle->internal;
	char*  s   = MwStringDuplicate(txt->lines[txt->line].line);

	s[txt->index] = 0;
	txt->cursor.x = MwTextWidth(handle, NULL, s);

	free(s);
}

/* keeps the cursor inside the text, it can be stale after the text was replaced */
static void clamp_cursor(MwWidget handle) {
	MwText txt     = handle->internal;
	int    changed = 0;
	int    len;

	if(arrlen(txt->lines) == 0) {
		MwTextLine l;

		l.line	= MwStringDuplicate("");
		l.width = 0;

		arrput(txt->lines, l);
	}

	if(txt->line < 0) {
		txt->line = 0;
		changed	  = 1;
	}
	if(txt->line > arrlen(txt->lines) - 1) {
		txt->line = arrlen(txt->lines) - 1;
		changed	  = 1;
	}

	len = strlen(txt->lines[txt->line].line);
	if(txt->index < 0) {
		txt->index = 0;
		changed	   = 1;
	}
	if(txt->index > len) {
		txt->index = len;
		changed	   = 1;
	}
	if(changed) {
		update_cursor_x(handle);
		txt->cursor.y = txt->line * MwTextHeight(handle, NULL, "M");
	}
}

static void mouse_down(MwWidget handle, void* mouse) {
	int	 th  = MwTextHeight(handle, NULL, "M");
	int	 bw  = border_width(handle);
	MwText	 txt = handle->internal;
	MwMouse* m   = mouse;
	char*	 text;
	char*	 line;
	int	 x = m->point.x - bw;
	int	 y = m->point.y - bw;
	int	 i;
	int	 before;

	if(m->button != MwMOUSE_LEFT) return;
	if(th <= 0 || arrlen(txt->lines) == 0) return;

	i = y < 0 ? 0 : y / th;
	if(i > arrlen(txt->lines) - 1) i = arrlen(txt->lines) - 1;

	text = txt->lines[i].line;
	line = malloc(strlen(text) + 1);
	line[0] = 0;

	txt->line     = i;
	txt->index    = 0;
	txt->cursor.x = 0;
	txt->cursor.y = i * th;

	before = 0;
	while(*text) {
		int c;
		int l = strlen(line);
		int n = MwUTF8ToUTF32(text, &c);
		int after;

		if(n == 0) break;

		/* copy the bytes as they are, index has to match the original line */
		memcpy(line + l, text, n);
		line[l + n] = 0;
		text += n;

		after = MwTextWidth(handle, NULL, line);
		if(x <= (before + after) / 2) break;

		txt->index    = l + n;
		txt->cursor.x = after;
		before	      = after;
	}

	free(line);

	MwForceRender(handle);
}

static void key(MwWidget handle, int key) {
	MwText	txt = handle->internal;
	char	u[5];
	char*	l;
	int	tw;
	MwPoint p;

	clamp_cursor(handle);

	if(key == MwKEY_ENTER && MwGetInteger(handle, MwNsingleLine)) return;

	switch(key) {
	case MwKEY_ENTER:
	{
		MwTextLine l;

		l.line	= MwStringDuplicate(txt->lines[txt->line].line + txt->index);
		l.width = MwTextWidth(handle, NULL, l.line);

		txt->lines[txt->line].line[txt->index] = 0;
		txt->lines[txt->line].width	       = MwTextWidth(handle, NULL, txt->lines[txt->line].line);

		arrins(txt->lines, txt->line + 1, l);
		calc_width(handle);
		layout(handle);

		txt->line++;
		txt->index    = 0;
		txt->cursor.x = 0;
		txt->cursor.y += MwTextHeight(handle, NULL, "M");

		p.x = 0;
		p.y = txt->cursor.y;

		MwForceRender(handle);
		MwDispatchUserHandler(handle, MwNchangedHandler, &p);
		return;
	}
	case MwKEY_BACKSPACE:
	{
		if(txt->index > 0) {
			char* text  = txt->lines[txt->line].line;
			int   start = 0;
			int   end   = 0;
			int   pos   = 0;

			while(text[pos]) {
				int c;
				int n = MwUTF8ToUTF32(text + pos, &c);

				if(n == 0) break;
				start = pos;
				pos += n;
				end = pos;
				if(end >= txt->index) break;
			}

			l = malloc(strlen(text) + 1);
			memcpy(l, text, start);
			strcpy(l + start, text + end);

			free(txt->lines[txt->line].line);
			txt->lines[txt->line].line  = l;
			txt->lines[txt->line].width = MwTextWidth(handle, NULL, txt->lines[txt->line].line);
			txt->index		    = start;
			update_cursor_x(handle);
		} else if(txt->line > 0) {
			char* text = MwStringConcat(txt->lines[txt->line - 1].line, txt->lines[txt->line].line);

			free(txt->lines[txt->line].line);
			arrdel(txt->lines, txt->line);

			txt->line--;
			txt->index    = strlen(txt->lines[txt->line].line);
			txt->cursor.x = MwTextWidth(handle, NULL, txt->lines[txt->line].line);
			txt->cursor.y -= MwTextHeight(handle, NULL, "M");

			free(txt->lines[txt->line].line);
			txt->lines[txt->line].line  = text;
			txt->lines[txt->line].width = MwTextWidth(handle, NULL, txt->lines[txt->line].line);
		}

		calc_width(handle);
		layout(handle);

		p.x = txt->cursor.x;
		p.y = txt->cursor.y;

		MwForceRender(handle);
		MwDispatchUserHandler(handle, MwNchangedHandler, &p);
		return;
	}
	case MwKEY_LEFT:
	case MwKEY_RIGHT:
	{
		char* text   = txt->lines[txt->line].line;
		int   pos    = 0;
		int   target = txt->index;

		while(text[pos]) {
			int c;
			int n = MwUTF8ToUTF32(text + pos, &c);

			if(n == 0) break;
			if(key == MwKEY_LEFT) {
				if(pos < txt->index) target = pos;
			} else if(pos + n > txt->index) {
				target = pos + n;
				break;
			}
			pos += n;
		}

		txt->index = target;
		update_cursor_x(handle);

		calc_width(handle);
		layout(handle);
		MwForceRender(handle);
		return;
	}
	case(MwKEY_CONTROL_FLAG | 'v'):
	{
		MwLLGetClipboard(handle->lowlevel, MwCLIPBOARD_MAIN);
		return;
	}
	}

	if(key & MwKEY_FLAG) return;

	u[MwUTF32ToUTF8(key, u)] = 0;

	l = malloc(strlen(txt->lines[txt->line].line) + strlen(u) + 1);

	memcpy(l, txt->lines[txt->line].line, txt->index);
	memcpy(l + txt->index, u, strlen(u));
	l[txt->index + strlen(u)] = 0;
	tw			  = MwTextWidth(handle, NULL, l);

	memcpy(l + txt->index + strlen(u), txt->lines[txt->line].line + txt->index, strlen(txt->lines[txt->line].line + txt->index));
	l[strlen(txt->lines[txt->line].line) + strlen(u)] = 0;

	free(txt->lines[txt->line].line);
	txt->lines[txt->line].line  = l;
	txt->lines[txt->line].width = MwTextWidth(handle, NULL, txt->lines[txt->line].line);
	calc_width(handle);
	layout(handle);

	txt->cursor.x = tw;
	txt->index += strlen(u);

	p.x = txt->cursor.x;
	p.y = txt->cursor.y;

	MwForceRender(handle);
	MwDispatchUserHandler(handle, MwNchangedHandler, &p);
}

static void clipboard(MwWidget handle, const char* data) {
	MwText txt = handle->internal;
	char*  l;
	int    tw;
	char*  clip = MwStringDuplicate(data);
	char*  last = clip;
	int    i;
	int    nl = 0;
	int    oldindex;
	char*  oldlinestr;

	clamp_cursor(handle);

	oldindex   = txt->index;
	oldlinestr = MwStringDuplicate(txt->lines[txt->line].line);

	for(i = 0;; i++) {
		if(clip[i] == '\n' && MwGetInteger(handle, MwNsingleLine)) {
			clip[i] = 0;
		}else if(clip[i] == '\n' || clip[i] == 0) {
			int c = clip[i];

			clip[i] = 0;

			l = malloc(((c == 0 || nl == 0) ? strlen(oldlinestr) : 0) + strlen(last) + 1);

			if(nl == 0) memcpy(l, oldlinestr, oldindex);
			memcpy(l + (nl == 0 ? oldindex : 0), last, strlen(last));
			l[(nl == 0 ? oldindex : 0) + strlen(last)] = 0;
			tw					   = MwTextWidth(handle, NULL, l);

			if(c == 0) {
				memcpy(l + (nl == 0 ? oldindex : 0) + strlen(last), oldlinestr + oldindex, strlen(oldlinestr + oldindex));
				l[(nl == 0 ? oldindex : 0) + strlen(last) + strlen(oldlinestr + oldindex)] = 0;
			}

			free(txt->lines[txt->line].line);
			txt->lines[txt->line].line  = l;
			txt->lines[txt->line].width = MwTextWidth(handle, NULL, txt->lines[txt->line].line);
			calc_width(handle);
			layout(handle);

			txt->cursor.x = tw;
			txt->index += strlen(last);

			if(c == '\n') {
				MwTextLine ln;

				ln.line	 = MwStringDuplicate("");
				ln.width = MwTextWidth(handle, NULL, ln.line);

				txt->line++;
				arrins(txt->lines, txt->line, ln);
				txt->index = 0;
				txt->cursor.y += MwTextHeight(handle, NULL, "M");
			}

			last = clip + i + 1;
			nl++;
			if(c == 0) break;
		} else if(clip[i] == '\r') {
			clip[i] = 0;
		}
	}

	free(oldlinestr);
	free(clip);

	calc_width(handle);
	layout(handle);
	MwForceRender(handle);
}

static int get_prop(MwWidget handle, const char* key, void* out) {
	if(strcmp(key, MwNtext) == 0) {
		char** s = (char**)out;
		int    i;
		MwText txt = handle->internal;
		int    sz  = 1;

		if(txt->force_prop) return -1;

		for(i = 0; i < arrlen(txt->lines); i++) {
			sz += strlen(txt->lines[i].line) + 2;
		}

		if(txt->result != NULL) free(txt->result);

		*s = txt->result = malloc(sz);
		**s		 = 0;

		for(i = 0; i < arrlen(txt->lines); i++) {
			strcat(*s, txt->lines[i].line);
			if(!MwGetInteger(handle, MwNsingleLine)){
#ifdef _WIN32
				strcat(*s, "\r\n");
#else
				strcat(*s, "\n");
#endif
			}
		}

		return 0;
	}

	return -1;
}

MwClassRec MwTextClassRec = {
    wcreate,	   /* create */
    destroy,	   /* destroy */
    draw,	   /* draw */
    NULL,	   /* click */
    NULL,	   /* parent_resize */
    prop_change,   /* prop_change */
    NULL,	   /* mouse_move */
    NULL,	   /* mouse_up */
    mouse_down,	   /* mouse_down */
    key,	   /* key */
    NULL,	   /* execute */
    NULL,	   /* tick */
    MwForceRender, /* resize */
    NULL,	   /* children_update */
    NULL,	   /* children_prop_change */
    clipboard,	   /* clipboard */
    NULL,	   /* props_change */
    NULL,	   /* drag_and_drop */
    get_prop,	   /* get_prop */
    NULL};
MwClass MwTextClass = &MwTextClassRec;

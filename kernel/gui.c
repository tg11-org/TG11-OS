/* The desktop: windows, taskbar, Start menu, and the Paint, editor, hex
   editor and file windows. Started by the gui command. */

#include "terminal.h"
#include "terminal_internal.h"

#include "screen.h"
#include "serial.h"
#include "fs.h"
#include "fat32.h"
#include "mouse.h"
#include "net.h"
#include "task.h"
#include "timer.h"
#include "usb.h"

/* ------------------------------------------------------------------ */
/* GUI / Desktop state                                                */
/* ------------------------------------------------------------------ */
#define GUI_MAX_WINDOWS    8
#define GUI_TITLEBAR_H    22
#define GUI_BORDER_W       2
#define GUI_TASKBAR_H     30
#define GUI_CURSOR_W      12
#define GUI_CURSOR_H      19
#define GUI_WIN_TEXT_COLS  80
#define GUI_WIN_TEXT_ROWS  25

/* Window types */
#define GUI_WTYPE_TERMINAL  0
#define GUI_WTYPE_PAINT     1
#define GUI_WTYPE_EDITOR    2
#define GUI_WTYPE_EXPLORER  3
#define GUI_WTYPE_HEXEDIT   4

/* File explorer constants */
#define GUI_EXPLORER_MAX    64
#define GUI_EXPLORER_NAME   40
#define GUI_EXPLORER_ITEM_H 16   /* pixel height per entry row */

/* Paint canvas constants */
#define GUI_PAINT_PALETTE_H  24
#define GUI_PAINT_TOOLBAR_H  20
#define GUI_PAINT_COLORS     16
#define GUI_PAINT_BUF_W     800
#define GUI_PAINT_BUF_H     600

/* Paint tools */
#define GUI_PAINT_TOOL_BRUSH  0
#define GUI_PAINT_TOOL_LINE   1
#define GUI_PAINT_TOOL_RECT   2
#define GUI_PAINT_TOOL_FILL   3
#define GUI_PAINT_TOOL_ERASER 4
#define GUI_PAINT_TOOL_COUNT  5

/* Resize handle */
#define GUI_RESIZE_HANDLE   10
#define GUI_MIN_WIN_W      120
#define GUI_MIN_WIN_H       80

/* Desktop theme system */
#define GUI_BUILTIN_THEMES  12
#define GUI_CUSTOM_THEMES    4
#define GUI_THEME_COUNT     (GUI_BUILTIN_THEMES + GUI_CUSTOM_THEMES)
struct gui_theme {
	const char *name;
	unsigned int desktop;
	unsigned int taskbar;
	unsigned int task_text;
	unsigned int titlebar;
	unsigned int title_inac;
	unsigned int title_text;
	unsigned int border;
	unsigned int winbg;
	unsigned int close_bg;
	unsigned int close_fg;
	unsigned int cursor;
	unsigned int cursor_brd;
	unsigned int start_bg;
	unsigned int start_fg;
	unsigned int clock_fg;
	unsigned int menu_bg;
	unsigned int menu_hl;
	unsigned int menu_text;
	unsigned int menu_sep;
};
static struct gui_theme gui_themes[GUI_THEME_COUNT] = {
	{ /* 0: Classic Teal (default) */
		"Classic Teal",
		0x008080, 0x1A1A2E, 0xCCCCCC, 0x2D2D7F, 0x555555, 0xFFFFFF,
		0x404040, 0x000000, 0xCC3333, 0xFFFFFF, 0xFFFFFF, 0x000000,
		0x2D5F2D, 0xFFFFFF, 0xFFFFFF, 0x2A2A3E, 0x4040A0, 0xFFFFFF, 0x555555
	},
	{ /* 1: Dark Mode */
		"Dark Mode",
		0x1E1E1E, 0x111111, 0xAAAAAA, 0x264F78, 0x3C3C3C, 0xDDDDDD,
		0x333333, 0x1E1E1E, 0xCC3333, 0xFFFFFF, 0xFFFFFF, 0x000000,
		0x264F78, 0xFFFFFF, 0xAAAAAA, 0x252526, 0x094771, 0xDDDDDD, 0x444444
	},
	{ /* 2: Ocean Blue */
		"Ocean Blue",
		0x1B4F72, 0x0B2545, 0xD4E6F1, 0x2980B9, 0x5D6D7E, 0xFFFFFF,
		0x1A5276, 0x0A1929, 0xE74C3C, 0xFFFFFF, 0xFFFFFF, 0x000000,
		0x1F618D, 0xFFFFFF, 0xD4E6F1, 0x154360, 0x2E86C1, 0xFFFFFF, 0x5D6D7E
	},
	{ /* 3: Forest Green */
		"Forest Green",
		0x1B4332, 0x081C15, 0xB7E4C7, 0x2D6A4F, 0x52796F, 0xFFFFFF,
		0x1B4332, 0x040D09, 0xCC3333, 0xFFFFFF, 0xFFFFFF, 0x000000,
		0x40916C, 0xFFFFFF, 0xB7E4C7, 0x2D6A4F, 0x52B788, 0xFFFFFF, 0x52796F
	},
	{ /* 4: Retro Amber */
		"Retro Amber",
		0x1A0F00, 0x0D0800, 0xFFA500, 0x5C3D00, 0x3A2500, 0xFFA500,
		0x2B1A00, 0x0D0800, 0xCC3333, 0xFFFFFF, 0xFFA500, 0x000000,
		0x5C3D00, 0xFFA500, 0xFFA500, 0x2B1A00, 0x7A5000, 0xFFA500, 0x5C3D00
	},
	{ /* 5: Neon Orange (cyberpunk) */
		"Neon Orange",
		0x0A0A0A, 0x141414, 0xFF6600, 0xFF4400, 0x331100, 0xFF6600,
		0xFF6600, 0x0A0A0A, 0xFF0000, 0x000000, 0xFF6600, 0x000000,
		0xFF4400, 0x000000, 0xFF6600, 0x1A1A1A, 0xFF6600, 0xFF6600, 0x662200
	},
	{ /* 6: Neon Blue (cyberpunk) */
		"Neon Blue",
		0x0A0A14, 0x0D0D1A, 0x00CCFF, 0x0066FF, 0x001A44, 0x00CCFF,
		0x0044AA, 0x0A0A14, 0xFF0044, 0xFFFFFF, 0x00CCFF, 0x000000,
		0x0066FF, 0x00CCFF, 0x00CCFF, 0x111122, 0x0066FF, 0x00CCFF, 0x003366
	},
	{ /* 7: Neon Red (cyberpunk) */
		"Neon Red",
		0x0A0A0A, 0x140A0A, 0xFF0044, 0xCC0033, 0x330011, 0xFF0044,
		0x660022, 0x0A0A0A, 0xFF0000, 0xFFFFFF, 0xFF0044, 0x000000,
		0xCC0033, 0xFF0044, 0xFF0044, 0x1A0A0A, 0xCC0033, 0xFF0044, 0x440011
	},
	{ /* 8: Neon Purple (cyberpunk) */
		"Neon Purple",
		0x0A0A14, 0x110A1A, 0xCC00FF, 0x8800CC, 0x220044, 0xCC00FF,
		0x550088, 0x0A0A14, 0xFF0066, 0xFFFFFF, 0xCC00FF, 0x000000,
		0x8800CC, 0xCC00FF, 0xCC00FF, 0x150A20, 0x8800CC, 0xCC00FF, 0x330055
	},
	{ /* 9: Neon Pink (synthwave) */
		"Neon Pink",
		0x0D0020, 0x150030, 0xFF69B4, 0xFF1493, 0x440044, 0xFF69B4,
		0x880066, 0x0D0020, 0xFF0066, 0xFFFFFF, 0xFF69B4, 0x000000,
		0xFF1493, 0x000000, 0xFF69B4, 0x1A0033, 0xFF1493, 0xFF69B4, 0x660044
	},
	{ /* 10: Cyber Yellow-Green */
		"Cyber Lime",
		0x0A0A0A, 0x0D1A0D, 0x00FF66, 0x009933, 0x002211, 0x00FF66,
		0x006633, 0x0A0A0A, 0xFF3300, 0xFFFFFF, 0x00FF66, 0x000000,
		0x009933, 0x00FF66, 0x00FF66, 0x0D1A0D, 0x009933, 0x00FF66, 0x004422
	},
	{ /* 11: Midnight Gold */
		"Midnight Gold",
		0x0D0D1A, 0x0A0A14, 0xFFD700, 0x997A00, 0x332200, 0xFFD700,
		0x665200, 0x0D0D1A, 0xCC3333, 0xFFFFFF, 0xFFD700, 0x000000,
		0x997A00, 0xFFD700, 0xFFD700, 0x111122, 0x997A00, 0xFFD700, 0x554400
	},
	/* Custom theme slots (initially empty — name NULL means unused) */
	{ 0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 },
	{ 0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 },
	{ 0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 },
	{ 0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 }
};
static int gui_current_theme = 0;
static int gui_theme_menu_open = 0; /* submenu state */

/* Active theme color accessors (read from current theme) */
#define GUI_COL_DESKTOP    gui_themes[gui_current_theme].desktop
#define GUI_COL_TASKBAR    gui_themes[gui_current_theme].taskbar
#define GUI_COL_TASK_TEXT  gui_themes[gui_current_theme].task_text
#define GUI_COL_TITLEBAR   gui_themes[gui_current_theme].titlebar
#define GUI_COL_TITLE_INAC gui_themes[gui_current_theme].title_inac
#define GUI_COL_TITLE_TEXT gui_themes[gui_current_theme].title_text
#define GUI_COL_BORDER     gui_themes[gui_current_theme].border
#define GUI_COL_WINBG      gui_themes[gui_current_theme].winbg
#define GUI_COL_CLOSE_BG   gui_themes[gui_current_theme].close_bg
#define GUI_COL_CLOSE_FG   gui_themes[gui_current_theme].close_fg
#define GUI_COL_CURSOR     gui_themes[gui_current_theme].cursor
#define GUI_COL_CURSOR_BRD gui_themes[gui_current_theme].cursor_brd
#define GUI_COL_START_BG   gui_themes[gui_current_theme].start_bg
#define GUI_COL_START_FG   gui_themes[gui_current_theme].start_fg
#define GUI_COL_CLOCK_FG   gui_themes[gui_current_theme].clock_fg
#define GUI_COL_MENU_BG    gui_themes[gui_current_theme].menu_bg
#define GUI_COL_MENU_HL    gui_themes[gui_current_theme].menu_hl
#define GUI_COL_MENU_TEXT  gui_themes[gui_current_theme].menu_text
#define GUI_COL_MENU_SEP   gui_themes[gui_current_theme].menu_sep

/* How bright a color looks: 0 for black, about 650 million for white. */
static unsigned long gui_brightness(unsigned int color)
{
	unsigned long r = (color >> 16) & 0xFF, g = (color >> 8) & 0xFF, b = color & 0xFF;
	return r * r * 2126 + g * g * 7152 + b * b * 722;
}

/* The contrast between two colors, times 10: from 10 to 210. */
static unsigned long gui_contrast(unsigned int a, unsigned int b)
{
	unsigned long x = gui_brightness(a), y = gui_brightness(b);
	unsigned long least = 32512500UL; /* no screen is quite black */
	if (x < y) { unsigned long t = x; x = y; y = t; }
	return (x + least) * 10 / (y + least);
}

/* The color for text on this background: the one of the theme, or black or
   white if that is hard to read there. Themes have one text color for menus
   and title bars, but the highlight can be close to it. */
static unsigned int gui_readable(unsigned int text, unsigned int bg)
{
	if (gui_contrast(text, bg) >= 23) return text;
	return gui_contrast(0xFFFFFF, bg) > gui_contrast(0x000000, bg) ? 0xFFFFFF : 0x000000;
}

struct gui_window {
	int x, y;              /* pixel position, top-left */
	int w, h;              /* pixel size (total including decorations) */
	int visible;
	int minimized;
	int order;             /* when it was opened: its place in the taskbar */
	int wtype;             /* GUI_WTYPE_TERMINAL, _PAINT, _EDITOR */
	char title[32];
	/* Terminal/Editor text buffer for this window */
	char text[GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS];
	unsigned char attrs[GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS];
	int text_col, text_row;   /* current cursor in text grid */
	int text_cols, text_rows; /* grid dimensions */
	int scroll_offset;
	/* Terminal: the command being typed */
	char line[INPUT_BUFFER_SIZE];
	int line_len;
	int line_pos;     /* where the next character goes */
	int line_start;   /* its first cell in the text grid, or -1 before the first key */
	int line_recall;  /* how far the arrow keys went back in the history */
	char line_draft[INPUT_BUFFER_SIZE]; /* what was typed before that */
	/* Paint-specific state */
	unsigned int paint_color;   /* current drawing color */
	int paint_drawing;          /* mouse held down = drawing */
	int paint_tool;             /* GUI_PAINT_TOOL_* */
	int paint_brush_size;       /* brush radius: 1,2,3,5 */
	int paint_line_x0, paint_line_y0; /* line/rect start point */
	int paint_line_x1, paint_line_y1; /* line/rect current end (preview) */
	/* Editor-specific state */
	int editor_modified;        /* unsaved changes flag */
	char filepath[128];         /* editor: opened file path; explorer: cwd */
	/* Hex editor state */
	unsigned char hex_data[GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS]; /* raw byte buffer */
	unsigned long hex_size;     /* number of bytes loaded */
	unsigned long hex_offset;   /* scroll offset in bytes (row-aligned) */
	unsigned long hex_cursor;   /* cursor position (byte index) */
	int hex_nibble;             /* 0=high nibble, 1=low nibble */
	/* Explorer-specific state */
	char explorer_names[GUI_EXPLORER_MAX][GUI_EXPLORER_NAME];
	int explorer_types[GUI_EXPLORER_MAX]; /* 1=dir, 0=file */
	int explorer_count;
	int explorer_selected;
	int explorer_scroll;
};

int gui_active = 0;
static struct gui_window gui_windows[GUI_MAX_WINDOWS];
static int gui_window_count = 0;
static int gui_focused = -1;
static int gui_next_order = 0;

/* Start menu state */
static int gui_start_menu_open = 0;

/* Forward declarations for GUI helpers */
static void gui_draw_start_menu(void);
static void gui_line_reset(struct gui_window *win);
static void gui_run_command(int widx);

/* Paint palette colors */
static const unsigned int gui_paint_palette[GUI_PAINT_COLORS] = {
	0x000000, 0xFFFFFF, 0xFF0000, 0x00FF00,
	0x0000FF, 0xFFFF00, 0xFF00FF, 0x00FFFF,
	0x800000, 0x008000, 0x000080, 0x808000,
	0x800080, 0x008080, 0xC0C0C0, 0x808080
};

/* Paint pixel backing buffer (shared across all paint windows — only one paints at a time) */
static unsigned int gui_paint_pixels[GUI_PAINT_BUF_W * GUI_PAINT_BUF_H];

/* Paint tool labels */
static const char *gui_paint_tool_names[GUI_PAINT_TOOL_COUNT] = {
	"Brush", "Line", "Rect", "Fill", "Eraser"
};

/* Mouse state for GUI */
static int gui_mouse_x = 0;
static int gui_mouse_y = 0;
static int gui_mouse_prev_x = 0;
static int gui_mouse_prev_y = 0;
static int gui_mouse_buttons = 0;
static int gui_mouse_prev_buttons = 0;
/* The last scancode was 0xE0, which arrow keys and others start with */
static int gui_key_extended = 0;
/* Save area under cursor */
static unsigned int gui_cursor_save[GUI_CURSOR_W * GUI_CURSOR_H];
static int gui_cursor_saved = 0;

/* Dragging state */
static int gui_drag_window = -1;
static int gui_drag_ox = 0;
static int gui_drag_oy = 0;

/* Resize state */
static int gui_resize_window = -1;
static int gui_resize_start_w = 0;
static int gui_resize_start_h = 0;
static int gui_resize_start_mx = 0;
static int gui_resize_start_my = 0;

/* Arrow cursor bitmap (12x19, 1=white, 2=black outline, 0=transparent) */
static const unsigned char gui_cursor_bitmap[GUI_CURSOR_H][GUI_CURSOR_W] = {
	{2,0,0,0,0,0,0,0,0,0,0,0},
	{2,2,0,0,0,0,0,0,0,0,0,0},
	{2,1,2,0,0,0,0,0,0,0,0,0},
	{2,1,1,2,0,0,0,0,0,0,0,0},
	{2,1,1,1,2,0,0,0,0,0,0,0},
	{2,1,1,1,1,2,0,0,0,0,0,0},
	{2,1,1,1,1,1,2,0,0,0,0,0},
	{2,1,1,1,1,1,1,2,0,0,0,0},
	{2,1,1,1,1,1,1,1,2,0,0,0},
	{2,1,1,1,1,1,1,1,1,2,0,0},
	{2,1,1,1,1,1,1,1,1,1,2,0},
	{2,1,1,1,1,1,2,2,2,2,2,0},
	{2,1,1,1,2,1,1,2,0,0,0,0},
	{2,1,1,2,0,2,1,1,2,0,0,0},
	{2,1,2,0,0,2,1,1,2,0,0,0},
	{2,2,0,0,0,0,2,1,1,2,0,0},
	{2,0,0,0,0,0,2,1,1,2,0,0},
	{0,0,0,0,0,0,0,2,2,0,0,0},
	{0,0,0,0,0,0,0,0,0,0,0,0}
};

static void gui_save_under_cursor(int mx, int my)
{
	int dy, dx;
	unsigned int sw = screen_fb_width();
	unsigned int sh = screen_fb_height();
	for (dy = 0; dy < GUI_CURSOR_H; dy++)
	{
		for (dx = 0; dx < GUI_CURSOR_W; dx++)
		{
			int px = mx + dx, py = my + dy;
			if (px >= 0 && (unsigned int)px < sw && py >= 0 && (unsigned int)py < sh)
				gui_cursor_save[dy * GUI_CURSOR_W + dx] = screen_fb_read_pixel((unsigned int)px, (unsigned int)py);
			else
				gui_cursor_save[dy * GUI_CURSOR_W + dx] = 0;
		}
	}
	gui_cursor_saved = 1;
}

static void gui_restore_under_cursor(int mx, int my)
{
	int dy, dx;
	unsigned int sw = screen_fb_width();
	unsigned int sh = screen_fb_height();
	if (!gui_cursor_saved) return;
	for (dy = 0; dy < GUI_CURSOR_H; dy++)
	{
		for (dx = 0; dx < GUI_CURSOR_W; dx++)
		{
			int px = mx + dx, py = my + dy;
			if (px >= 0 && (unsigned int)px < sw && py >= 0 && (unsigned int)py < sh)
				screen_fb_plot_pixel((unsigned int)px, (unsigned int)py, gui_cursor_save[dy * GUI_CURSOR_W + dx]);
		}
	}
	gui_cursor_saved = 0;
}

static void gui_draw_cursor(int mx, int my)
{
	int dy, dx;
	unsigned int sw = screen_fb_width();
	unsigned int sh = screen_fb_height();
	gui_save_under_cursor(mx, my);
	for (dy = 0; dy < GUI_CURSOR_H; dy++)
	{
		for (dx = 0; dx < GUI_CURSOR_W; dx++)
		{
			unsigned char b = gui_cursor_bitmap[dy][dx];
			if (b == 0) continue;
			int px = mx + dx, py = my + dy;
			if (px >= 0 && (unsigned int)px < sw && py >= 0 && (unsigned int)py < sh)
			{
				unsigned int color = (b == 1) ? GUI_COL_CURSOR : GUI_COL_CURSOR_BRD;
				screen_fb_plot_pixel((unsigned int)px, (unsigned int)py, color);
			}
		}
	}
}

static void gui_draw_desktop(void)
{
	unsigned int sw = screen_fb_width();
	unsigned int sh = screen_fb_height();
	/* Desktop area */
	screen_fb_fill_rect(0, 0, sw, sh - GUI_TASKBAR_H, GUI_COL_DESKTOP);
	/* Taskbar */
	screen_fb_fill_rect(0, sh - GUI_TASKBAR_H, sw, GUI_TASKBAR_H, GUI_COL_TASKBAR);
	/* Taskbar top line */
	screen_fb_fill_rect(0, sh - GUI_TASKBAR_H, sw, 1, 0x444444);
}

/* Day of the week of a date, 0 = Sunday */
static int gui_weekday(int year, int mon, int day)
{
	static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
	if (mon < 3) year--;
	return (year + year / 4 - year / 100 + year / 400 + t[mon - 1] + day) % 7;
}

/* Hours that US Eastern time is behind UTC: 4 in summer, from the second
   Sunday of March 07:00 UTC to the first Sunday of November 06:00 UTC,
   and 5 in winter. */
static int gui_eastern_offset(int year, int mon, int day, int hr)
{
	int sunday;
	if (mon < 3 || mon > 11) return 5;
	if (mon > 3 && mon < 11) return 4;
	sunday = 1 + (7 - gui_weekday(year, mon, 1)) % 7; /* the first one */
	if (mon == 3)
	{
		sunday += 7;
		return (day > sunday || (day == sunday && hr >= 7)) ? 4 : 5;
	}
	return (day < sunday || (day == sunday && hr < 6)) ? 4 : 5;
}

static void gui_draw_taskbar_clock(void)
{
	int sec, min, hr, day, mon, yr, pm;
	unsigned char status_b;
	char tbuf[16];
	unsigned int sw = screen_fb_width();
	unsigned int sh = screen_fb_height();

	while (rtc_read(0x0A) & 0x80) {}
	sec = rtc_read(0x00);
	min = rtc_read(0x02);
	hr  = rtc_read(0x04);
	day = rtc_read(0x07);
	mon = rtc_read(0x08);
	yr  = rtc_read(0x09);
	status_b = rtc_read(0x0B);
	pm = hr & 0x80;
	hr &= 0x7F;
	if (!(status_b & 0x04))
	{
		sec = bcd_to_bin((unsigned char)sec);
		min = bcd_to_bin((unsigned char)min);
		hr  = bcd_to_bin((unsigned char)hr);
		day = bcd_to_bin((unsigned char)day);
		mon = bcd_to_bin((unsigned char)mon);
		yr  = bcd_to_bin((unsigned char)yr);
	}
	if (!(status_b & 0x02)) hr = hr % 12 + (pm ? 12 : 0);
	if (mon < 1 || mon > 12) mon = 1;

	/* The hardware clock runs in UTC, the taskbar shows US Eastern time */
	hr = (hr + 24 - gui_eastern_offset(2000 + yr, mon, day, hr)) % 24;

	tbuf[0] = (char)('0' + hr / 10);
	tbuf[1] = (char)('0' + hr % 10);
	tbuf[2] = ':';
	tbuf[3] = (char)('0' + min / 10);
	tbuf[4] = (char)('0' + min % 10);
	tbuf[5] = ':';
	tbuf[6] = (char)('0' + sec / 10);
	tbuf[7] = (char)('0' + sec % 10);
	tbuf[8] = '\0';

	{
		unsigned int tx = sw - 80;
		unsigned int ty = sh - GUI_TASKBAR_H + (GUI_TASKBAR_H - screen_fb_cell_h()) / 2;
		/* clear clock area */
		screen_fb_fill_rect(tx - 4, sh - GUI_TASKBAR_H + 1, 84, GUI_TASKBAR_H - 1, GUI_COL_TASKBAR);
		screen_fb_draw_string(tx, ty, tbuf, GUI_COL_CLOCK_FG, GUI_COL_TASKBAR);
	}
}

#define GUI_TASKBAR_FIRST_X  70  /* right of the Start button */
#define GUI_TASKBAR_CLOCK_W  92
#define GUI_TASKBAR_BUTTON_W 140 /* less when many windows are open */

/* Index of the window at a position of the taskbar, or -1. Clicking a window
   changes the drawing order (gui_windows), but not its taskbar position. */
static int gui_taskbar_window(int pos)
{
	int i, k, smaller;
	for (i = 0; i < gui_window_count; i++)
	{
		smaller = 0;
		for (k = 0; k < gui_window_count; k++)
			if (gui_windows[k].order < gui_windows[i].order) smaller++;
		if (smaller == pos) return i;
	}
	return -1;
}

static void gui_taskbar_button(int pos, int *x, int *w)
{
	int space = (int)screen_fb_width() - GUI_TASKBAR_FIRST_X - GUI_TASKBAR_CLOCK_W;
	int each = GUI_TASKBAR_BUTTON_W + 4;
	if (gui_window_count > 0 && each * gui_window_count > space) each = space / gui_window_count;
	*x = GUI_TASKBAR_FIRST_X + pos * each;
	*w = each - 4;
}

/* Index of the window whose taskbar button is at a point, or -1 */
static int gui_taskbar_hit(int px, int py)
{
	int i, x, w;
	int by = (int)screen_fb_height() - GUI_TASKBAR_H;
	if (py < by) return -1;
	for (i = 0; i < gui_window_count; i++)
	{
		gui_taskbar_button(i, &x, &w);
		if (px >= x && px < x + w) return gui_taskbar_window(i);
	}
	return -1;
}

static void gui_draw_taskbar_items(void)
{
	int i;
	unsigned int sh = screen_fb_height();
	unsigned int bx = 6;
	unsigned int by = sh - GUI_TASKBAR_H + 4;
	unsigned int bh = GUI_TASKBAR_H - 8;

	/* Start button */
	screen_fb_fill_rect(bx, by, 56, bh, GUI_COL_START_BG);
	screen_fb_draw_string(bx + 8, by + (bh - screen_fb_cell_h()) / 2, "Start",
		gui_readable(GUI_COL_START_FG, GUI_COL_START_BG), GUI_COL_START_BG);

	/* Window buttons, in the order in which the windows were opened */
	for (i = 0; i < gui_window_count; i++)
	{
		int idx = gui_taskbar_window(i);
		int x, w, active;
		unsigned int bg;
		if (idx < 0) break;
		gui_taskbar_button(i, &x, &w);
		active = (idx == gui_focused && !gui_windows[idx].minimized);
		bg = active ? 0x3A3A5E : 0x2A2A3E;
		screen_fb_fill_rect((unsigned int)x, by, (unsigned int)w, bh, bg);
		if (active)
			screen_fb_fill_rect((unsigned int)x, by + bh - 2, (unsigned int)w, 2, GUI_COL_TASK_TEXT);
		screen_fb_set_clip(x + 4, (int)by, w - 8, (int)bh);
		screen_fb_draw_string((unsigned int)(x + 8), by + (bh - screen_fb_cell_h()) / 2,
			gui_windows[idx].title, gui_windows[idx].minimized ? 0x888888 : GUI_COL_TASK_TEXT, bg);
		screen_fb_reset_clip();
	}
}

/* ── Paint pixel buffer helpers ───────────────────────────────────── */

static void gui_paint_buf_clear(void)
{
	int i;
	for (i = 0; i < GUI_PAINT_BUF_W * GUI_PAINT_BUF_H; i++)
		gui_paint_pixels[i] = 0xFFFFFF;
}

/* Paint operations are clipped to the part of the canvas that is visible
   in the window, so strokes and fills never land in hidden buffer areas. */
static int gui_paint_clip_w = GUI_PAINT_BUF_W;
static int gui_paint_clip_h = GUI_PAINT_BUF_H;

static void gui_paint_set_clip(int w, int h)
{
	if (w > GUI_PAINT_BUF_W) w = GUI_PAINT_BUF_W;
	if (h > GUI_PAINT_BUF_H) h = GUI_PAINT_BUF_H;
	if (w < 0) w = 0;
	if (h < 0) h = 0;
	gui_paint_clip_w = w;
	gui_paint_clip_h = h;
}

static void gui_paint_buf_set(int px, int py, unsigned int color)
{
	if (px >= 0 && px < gui_paint_clip_w && py >= 0 && py < gui_paint_clip_h)
		gui_paint_pixels[py * GUI_PAINT_BUF_W + px] = color;
}

static unsigned int gui_paint_buf_get(int px, int py)
{
	if (px >= 0 && px < gui_paint_clip_w && py >= 0 && py < gui_paint_clip_h)
		return gui_paint_pixels[py * GUI_PAINT_BUF_W + px];
	return 0xFFFFFF;
}

/* Draw a filled circle of given radius into paint buffer */
static void gui_paint_brush_circle(int bx, int by, int radius, unsigned int color)
{
	int dy, dx;
	for (dy = -radius; dy <= radius; dy++)
		for (dx = -radius; dx <= radius; dx++)
			if (dx * dx + dy * dy <= radius * radius)
				gui_paint_buf_set(bx + dx, by + dy, color);
}

/* Bresenham line into paint buffer */
static void gui_paint_buf_line(int x0, int y0, int x1, int y1, int radius, unsigned int color)
{
	int dx = x1 - x0;
	int dy = y1 - y0;
	int sx = (dx > 0) ? 1 : -1;
	int sy = (dy > 0) ? 1 : -1;
	int adx = dx * sx, ady = dy * sy;
	int err, e2;
	if (adx == 0 && ady == 0) { gui_paint_brush_circle(x0, y0, radius, color); return; }
	err = adx - ady;
	for (;;)
	{
		gui_paint_brush_circle(x0, y0, radius, color);
		if (x0 == x1 && y0 == y1) break;
		e2 = err * 2;
		if (e2 > -ady) { err -= ady; x0 += sx; }
		if (e2 < adx) { err += adx; y0 += sy; }
	}
}

/* Draw a rectangle outline into paint buffer */
static void gui_paint_buf_rect(int x0, int y0, int x1, int y1, int radius, unsigned int color)
{
	gui_paint_buf_line(x0, y0, x1, y0, radius, color);
	gui_paint_buf_line(x1, y0, x1, y1, radius, color);
	gui_paint_buf_line(x1, y1, x0, y1, radius, color);
	gui_paint_buf_line(x0, y1, x0, y0, radius, color);
}

/* Flood fill in paint buffer (scanline, 4-connected).
   Filled pixels are first marked with a colour no palette entry can have,
   so a fill colour that already exists elsewhere is never mistaken for
   fill progress. If the seed stack ever runs out, the canvas is rescanned
   for unfilled pixels touching the marked area, so the fill always
   completes instead of leaving gaps. */
#define GUI_PAINT_FILL_MARK  0xFF000000U
#define GUI_PAINT_FILL_STACK 32768
static unsigned int gui_paint_fill_stack[GUI_PAINT_FILL_STACK];

static void gui_paint_buf_flood(int sx, int sy, unsigned int fill_color)
{
	int sp = 0;
	int overflow;
	int w = gui_paint_clip_w;
	int h = gui_paint_clip_h;
	int x, y;
	unsigned int target;

	if (sx < 0 || sx >= w || sy < 0 || sy >= h) return;
	target = gui_paint_buf_get(sx, sy);
	if (target == fill_color) return;

#define GUI_FILL_PUSH(px_, py_) \
	do { \
		if (sp < GUI_PAINT_FILL_STACK) gui_paint_fill_stack[sp++] = ((unsigned int)(py_) << 16) | (unsigned int)(px_); \
		else overflow = 1; \
	} while (0)

	overflow = 0;
	GUI_FILL_PUSH(sx, sy);
	for (;;)
	{
		while (sp > 0)
		{
			unsigned int seed = gui_paint_fill_stack[--sp];
			int cx = (int)(seed & 0xFFFFU);
			int cy = (int)(seed >> 16);
			int lx, rx, ny;
			if (gui_paint_buf_get(cx, cy) != target) continue;
			lx = cx;
			while (lx > 0 && gui_paint_buf_get(lx - 1, cy) == target) lx--;
			rx = cx;
			while (rx < w - 1 && gui_paint_buf_get(rx + 1, cy) == target) rx++;
			for (x = lx; x <= rx; x++)
				gui_paint_pixels[cy * GUI_PAINT_BUF_W + x] = GUI_PAINT_FILL_MARK;
			/* One seed per run of target pixels on the rows above and below */
			for (ny = cy - 1; ny <= cy + 1; ny += 2)
			{
				int in_run = 0;
				if (ny < 0 || ny >= h) continue;
				for (x = lx; x <= rx; x++)
				{
					if (gui_paint_buf_get(x, ny) == target)
					{
						if (!in_run) { GUI_FILL_PUSH(x, ny); in_run = 1; }
					}
					else in_run = 0;
				}
			}
		}
		if (!overflow) break;
		/* Stack ran out at some point: find any target pixel that touches
		   the filled area and keep going from there. */
		overflow = 0;
		for (y = 0; y < h; y++)
		{
			for (x = 0; x < w; x++)
			{
				if (gui_paint_pixels[y * GUI_PAINT_BUF_W + x] != target) continue;
				if ((x > 0 && gui_paint_pixels[y * GUI_PAINT_BUF_W + x - 1] == GUI_PAINT_FILL_MARK) ||
				    (x < w - 1 && gui_paint_pixels[y * GUI_PAINT_BUF_W + x + 1] == GUI_PAINT_FILL_MARK) ||
				    (y > 0 && gui_paint_pixels[(y - 1) * GUI_PAINT_BUF_W + x] == GUI_PAINT_FILL_MARK) ||
				    (y < h - 1 && gui_paint_pixels[(y + 1) * GUI_PAINT_BUF_W + x] == GUI_PAINT_FILL_MARK))
					GUI_FILL_PUSH(x, y);
			}
		}
		if (sp == 0) break;
	}
#undef GUI_FILL_PUSH

	for (y = 0; y < h; y++)
		for (x = 0; x < w; x++)
			if (gui_paint_pixels[y * GUI_PAINT_BUF_W + x] == GUI_PAINT_FILL_MARK)
				gui_paint_pixels[y * GUI_PAINT_BUF_W + x] = fill_color;
}

/* Draw a line/rect preview straight to the screen (not the buffer) while
   the mouse is held, clipped to the visible canvas. */
static void gui_paint_preview_dot(int ox, int oy, int vw, int vh, int bx, int by, int radius, unsigned int color)
{
	int dy, dx;
	for (dy = -radius; dy <= radius; dy++)
		for (dx = -radius; dx <= radius; dx++)
		{
			int px = bx + dx, py = by + dy;
			if (dx * dx + dy * dy > radius * radius) continue;
			if (px < 0 || py < 0 || px >= vw || py >= vh) continue;
			screen_fb_plot_pixel((unsigned int)(ox + px), (unsigned int)(oy + py), color);
		}
}

static void gui_paint_preview_line(int ox, int oy, int vw, int vh, int x0, int y0, int x1, int y1, int radius, unsigned int color)
{
	int dx = x1 - x0;
	int dy = y1 - y0;
	int sx = (dx > 0) ? 1 : -1;
	int sy = (dy > 0) ? 1 : -1;
	int adx = dx * sx, ady = dy * sy;
	int err = adx - ady, e2;
	for (;;)
	{
		gui_paint_preview_dot(ox, oy, vw, vh, x0, y0, radius, color);
		if (x0 == x1 && y0 == y1) break;
		e2 = err * 2;
		if (e2 > -ady) { err -= ady; x0 += sx; }
		if (e2 < adx) { err += adx; y0 += sy; }
	}
}

static void gui_draw_window(int idx)
{
	struct gui_window *win;
	unsigned int fw, fh;
	int cx, cy, cw, ch;
	int r, c;

	if (idx < 0 || idx >= gui_window_count) return;
	win = &gui_windows[idx];
	if (!win->visible || win->minimized) return;

	fw = screen_fb_font_w();
	fh = screen_fb_cell_h();

	/* Border */
	screen_fb_fill_rect((unsigned int)win->x, (unsigned int)win->y, (unsigned int)win->w, (unsigned int)win->h, GUI_COL_BORDER);

	/* Title bar */
	{
		unsigned int tb_color = (idx == gui_focused) ? GUI_COL_TITLEBAR : GUI_COL_TITLE_INAC;
		screen_fb_fill_rect((unsigned int)(win->x + GUI_BORDER_W), (unsigned int)(win->y + GUI_BORDER_W),
			(unsigned int)(win->w - GUI_BORDER_W * 2), GUI_TITLEBAR_H, tb_color);
		screen_fb_set_clip(win->x + GUI_BORDER_W, win->y + GUI_BORDER_W,
			win->w - GUI_BORDER_W * 2 - 44, GUI_TITLEBAR_H);
		screen_fb_draw_string((unsigned int)(win->x + GUI_BORDER_W + 6),
			(unsigned int)(win->y + GUI_BORDER_W + (GUI_TITLEBAR_H - fh) / 2),
			win->title, gui_readable(GUI_COL_TITLE_TEXT, tb_color), tb_color);
		screen_fb_reset_clip();
	}

	/* Minimize button (left of the close button) */
	{
		unsigned int mbx = (unsigned int)(win->x + win->w - GUI_BORDER_W - 40);
		unsigned int mby = (unsigned int)(win->y + GUI_BORDER_W + 2);
		screen_fb_fill_rect(mbx, mby, 18, 18, GUI_COL_BORDER);
		screen_fb_fill_rect(mbx + 5, mby + 12, 8, 2, gui_readable(GUI_COL_TITLE_TEXT, GUI_COL_BORDER));
	}

	/* Close button (right side of title bar) */
	{
		unsigned int cbx = (unsigned int)(win->x + win->w - GUI_BORDER_W - 20);
		unsigned int cby = (unsigned int)(win->y + GUI_BORDER_W + 2);
		screen_fb_fill_rect(cbx, cby, 18, 18, GUI_COL_CLOSE_BG);
		screen_fb_draw_char(cbx + 5, cby + (18 - fh) / 2, 'X', GUI_COL_CLOSE_FG, GUI_COL_CLOSE_BG);
	}

	/* Content area */
	cx = win->x + GUI_BORDER_W;
	cy = win->y + GUI_BORDER_W + GUI_TITLEBAR_H;
	cw = win->w - GUI_BORDER_W * 2;
	ch = win->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H;
	screen_fb_set_clip(cx, cy, cw, ch); /* nothing leaves a small window */

	if (win->wtype == GUI_WTYPE_PAINT)
	{
		/* Paint: toolbar + canvas from pixel buffer + palette bar */
		int toolbar_y = cy;
		int canvas_y = cy + GUI_PAINT_TOOLBAR_H;
		int canvas_h = ch - GUI_PAINT_PALETTE_H - GUI_PAINT_TOOLBAR_H;
		int palette_y = canvas_y + canvas_h;

		if (canvas_h < 1) canvas_h = 1;

		/* ── Toolbar ── */
		screen_fb_fill_rect((unsigned int)cx, (unsigned int)toolbar_y,
			(unsigned int)cw, GUI_PAINT_TOOLBAR_H, 0x444444);
		{
			int ti;
			int btn_w = 50;
			for (ti = 0; ti < GUI_PAINT_TOOL_COUNT; ti++)
			{
				int bx2 = cx + 4 + ti * (btn_w + 4);
				int by2 = toolbar_y + 2;
				unsigned int bg = (win->paint_tool == ti) ? 0x888888 : 0x555555;
				screen_fb_fill_rect((unsigned int)bx2, (unsigned int)by2,
					(unsigned int)btn_w, GUI_PAINT_TOOLBAR_H - 4, bg);
				screen_fb_draw_string((unsigned int)(bx2 + 4), (unsigned int)(by2 + 1),
					gui_paint_tool_names[ti], 0xFFFFFF, bg);
			}
			/* Show brush size indicator */
			{
				char sz_str[12];
				int bx3 = cx + 4 + GUI_PAINT_TOOL_COUNT * (btn_w + 4) + 8;
				sz_str[0] = 'S'; sz_str[1] = 'z'; sz_str[2] = ':';
				sz_str[3] = (char)('0' + win->paint_brush_size);
				sz_str[4] = '\0';
				screen_fb_draw_string((unsigned int)bx3, (unsigned int)(toolbar_y + 3),
					sz_str, 0xCCCCCC, 0x444444);
			}
		}

		/* ── Canvas from pixel buffer ── */
		{
			int draw_w = cw;
			int draw_h = canvas_h;
			if (draw_w > GUI_PAINT_BUF_W) draw_w = GUI_PAINT_BUF_W;
			if (draw_h > GUI_PAINT_BUF_H) draw_h = GUI_PAINT_BUF_H;
			if (draw_w > 0 && draw_h > 0)
				screen_fb_blit((unsigned int)cx, (unsigned int)canvas_y, (unsigned int)draw_w, (unsigned int)draw_h,
					gui_paint_pixels, GUI_PAINT_BUF_W);
			/* Live preview of a line/rect being dragged out */
			if (win->paint_drawing && draw_w > 0 && draw_h > 0 &&
			    (win->paint_tool == GUI_PAINT_TOOL_LINE || win->paint_tool == GUI_PAINT_TOOL_RECT))
			{
				int x0 = win->paint_line_x0, y0 = win->paint_line_y0;
				int x1 = win->paint_line_x1, y1 = win->paint_line_y1;
				int r = win->paint_brush_size;
				unsigned int pc = win->paint_color;
				if (win->paint_tool == GUI_PAINT_TOOL_LINE)
					gui_paint_preview_line(cx, canvas_y, draw_w, draw_h, x0, y0, x1, y1, r, pc);
				else
				{
					gui_paint_preview_line(cx, canvas_y, draw_w, draw_h, x0, y0, x1, y0, r, pc);
					gui_paint_preview_line(cx, canvas_y, draw_w, draw_h, x1, y0, x1, y1, r, pc);
					gui_paint_preview_line(cx, canvas_y, draw_w, draw_h, x1, y1, x0, y1, r, pc);
					gui_paint_preview_line(cx, canvas_y, draw_w, draw_h, x0, y1, x0, y0, r, pc);
				}
			}
			/* Fill any extra space (if window is wider/taller than buffer) */
			if (cw > GUI_PAINT_BUF_W)
				screen_fb_fill_rect((unsigned int)(cx + GUI_PAINT_BUF_W), (unsigned int)canvas_y,
					(unsigned int)(cw - GUI_PAINT_BUF_W), (unsigned int)canvas_h, 0xCCCCCC);
			if (canvas_h > GUI_PAINT_BUF_H)
				screen_fb_fill_rect((unsigned int)cx, (unsigned int)(canvas_y + GUI_PAINT_BUF_H),
					(unsigned int)cw, (unsigned int)(canvas_h - GUI_PAINT_BUF_H), 0xCCCCCC);
		}

		/* ── Palette bar ── */
		screen_fb_fill_rect((unsigned int)cx, (unsigned int)palette_y,
			(unsigned int)cw, GUI_PAINT_PALETTE_H, 0x333333);
		{
			int pi;
			int swatch_w = cw / GUI_PAINT_COLORS;
			if (swatch_w < 8) swatch_w = 8;
			for (pi = 0; pi < GUI_PAINT_COLORS; pi++)
			{
				int sx = cx + pi * swatch_w + 2;
				int sy = palette_y + 3;
				int ssz = GUI_PAINT_PALETTE_H - 6;
				screen_fb_fill_rect((unsigned int)sx, (unsigned int)sy,
					(unsigned int)swatch_w - 4, (unsigned int)ssz, gui_paint_palette[pi]);
				/* Highlight selected color */
				if (gui_paint_palette[pi] == win->paint_color)
				{
					screen_fb_fill_rect((unsigned int)sx, (unsigned int)(sy - 2),
						(unsigned int)swatch_w - 4, 2, 0xFFFF00);
				}
			}
		}
	}
	else if (win->wtype == GUI_WTYPE_EDITOR)
	{
		/* Editor: blue background text area with scrolling */
		int vis_rows = ch / (int)fh - 1; /* -1 for status bar */
		if (vis_rows < 1) vis_rows = 1;
		if (vis_rows > win->text_rows) vis_rows = win->text_rows;

		screen_fb_fill_rect((unsigned int)cx, (unsigned int)cy, (unsigned int)cw, (unsigned int)ch, 0x000080);

		/* Auto-scroll: ensure cursor row is visible */
		if (win->text_row < win->scroll_offset) win->scroll_offset = win->text_row;
		if (win->text_row >= win->scroll_offset + vis_rows) win->scroll_offset = win->text_row - vis_rows + 1;
		if (win->scroll_offset < 0) win->scroll_offset = 0;

		/* Render visible text content with scroll offset */
		for (r = 0; r < vis_rows; r++)
		{
			int src_row = r + win->scroll_offset;
			if (src_row >= win->text_rows) break;
			for (c = 0; c < win->text_cols; c++)
			{
				int offset = src_row * win->text_cols + c;
				char ch_char = win->text[offset];
				int px = cx + c * (int)fw;
				if (px + (int)fw > cx + cw) break; /* clip to content width */
				if (ch_char == '\0') ch_char = ' ';
				screen_fb_draw_char((unsigned int)px, (unsigned int)(cy + r * (int)fh),
					ch_char, 0xFFFFFF, 0x000080);
			}
		}

		/* Text cursor (relative to scroll offset) */
		if (idx == gui_focused && win->text_row >= win->scroll_offset &&
		    win->text_row < win->scroll_offset + vis_rows &&
		    win->text_col < win->text_cols)
		{
			unsigned int cur_x = (unsigned int)(cx + win->text_col * (int)fw);
			unsigned int cur_y = (unsigned int)(cy + (win->text_row - win->scroll_offset) * (int)fh);
			screen_fb_fill_rect(cur_x, cur_y, fw, fh, 0xFFFFFF);
			{
				int offset = win->text_row * win->text_cols + win->text_col;
				char ch_char = win->text[offset];
				if (ch_char == '\0' || ch_char == ' ') ch_char = ' ';
				screen_fb_draw_char(cur_x, cur_y, ch_char, 0x000080, 0xFFFFFF);
			}
		}

		/* Status bar at bottom: filepath + row/col + modified + Ctrl+S hint */
		{
			char status[80];
			int si = 0;
			/* Show filepath if any */
			if (win->filepath[0])
			{
				int pi = 0;
				while (win->filepath[pi] && si < 30) status[si++] = win->filepath[pi++];
				status[si++] = ' ';
			}
			status[si++] = 'L';
			{
				char numbuf[8];
				int ni = 0, val = win->text_row + 1;
				if (val == 0) numbuf[ni++] = '0';
				else { char tmp[8]; int ti = 0; while (val > 0) { tmp[ti++] = '0' + val % 10; val /= 10; } while (ti > 0) numbuf[ni++] = tmp[--ti]; }
				numbuf[ni] = '\0';
				{ int k; for (k = 0; numbuf[k]; k++) status[si++] = numbuf[k]; }
			}
			status[si++] = ' ';
			status[si++] = 'C';
			{
				char numbuf[8];
				int ni = 0, val = win->text_col + 1;
				if (val == 0) numbuf[ni++] = '0';
				else { char tmp[8]; int ti = 0; while (val > 0) { tmp[ti++] = '0' + val % 10; val /= 10; } while (ti > 0) numbuf[ni++] = tmp[--ti]; }
				numbuf[ni] = '\0';
				{ int k; for (k = 0; numbuf[k]; k++) status[si++] = numbuf[k]; }
			}
			if (win->editor_modified) { status[si++] = ' '; status[si++] = '*'; }
			{ const char *h = " ^S=Save"; int hi = 0; while (h[hi] && si < 78) status[si++] = h[hi++]; }
			status[si] = '\0';
			screen_fb_fill_rect((unsigned int)cx, (unsigned int)(cy + ch - (int)fh),
				(unsigned int)cw, fh, 0x008080);
			screen_fb_draw_string((unsigned int)cx, (unsigned int)(cy + ch - (int)fh),
				status, 0xFFFFFF, 0x008080);
		}
	}
	else if (win->wtype == GUI_WTYPE_EXPLORER)
	{
		/* File explorer: path bar + scrollable file list */
		int bar_h = (int)fh + 4; /* path/status bar at top */
		int list_y = cy + bar_h;
		int list_h = ch - bar_h;
		int visible_rows = list_h / GUI_EXPLORER_ITEM_H;
		int ei;

		/* Background */
		screen_fb_fill_rect((unsigned int)cx, (unsigned int)cy, (unsigned int)cw, (unsigned int)ch, 0xFFFFFF);

		/* Path bar */
		screen_fb_fill_rect((unsigned int)cx, (unsigned int)cy, (unsigned int)cw, (unsigned int)bar_h, 0xE0E0E0);
		screen_fb_draw_string((unsigned int)(cx + 4), (unsigned int)(cy + 2),
			win->filepath, 0x000000, 0xE0E0E0);

		/* ".." entry at top if not root */
		{
			int row_idx = 0;
			int start = win->explorer_scroll;
			int has_parent = (win->filepath[0] != '\0' &&
			                  !(win->filepath[0] == '/' && win->filepath[1] == '\0'));

			if (has_parent && start == 0)
			{
				int ey = list_y + row_idx * GUI_EXPLORER_ITEM_H;
				unsigned int bg = (win->explorer_selected == -1) ? 0x3399FF : 0xFFFFFF;
				unsigned int fg = (win->explorer_selected == -1) ? 0xFFFFFF : 0x000000;
				if (ey + GUI_EXPLORER_ITEM_H <= cy + ch)
				{
					screen_fb_fill_rect((unsigned int)cx, (unsigned int)ey, (unsigned int)cw, GUI_EXPLORER_ITEM_H, bg);
					screen_fb_draw_string((unsigned int)(cx + 20), (unsigned int)(ey + 1),
						"[..] Up", fg, bg);
				}
				row_idx++;
			}

			/* File entries */
			for (ei = start; ei < win->explorer_count && row_idx < visible_rows; ei++)
			{
				int ey = list_y + row_idx * GUI_EXPLORER_ITEM_H;
				unsigned int bg = (ei == win->explorer_selected) ? 0x3399FF : 0xFFFFFF;
				unsigned int fg = (ei == win->explorer_selected) ? 0xFFFFFF : 0x000000;
				if (ey + GUI_EXPLORER_ITEM_H > cy + ch) break;

				screen_fb_fill_rect((unsigned int)cx, (unsigned int)ey, (unsigned int)cw, GUI_EXPLORER_ITEM_H, bg);

				/* Icon prefix */
				if (win->explorer_types[ei])
				{
					/* Directory: folder icon */
					screen_fb_draw_string((unsigned int)(cx + 4), (unsigned int)(ey + 1),
						"[D]", (ei == win->explorer_selected) ? 0xFFFF00 : 0xCC9900, bg);
				}
				else
				{
					/* File icon */
					screen_fb_draw_string((unsigned int)(cx + 4), (unsigned int)(ey + 1),
						" - ", (ei == win->explorer_selected) ? 0xCCCCCC : 0x666666, bg);
				}

				/* Name */
				screen_fb_draw_string((unsigned int)(cx + 30), (unsigned int)(ey + 1),
					win->explorer_names[ei], fg, bg);

				row_idx++;
			}

			/* Scrollbar track if content overflows */
			{
				int total_items = win->explorer_count + (has_parent ? 1 : 0);
				if (total_items > visible_rows && list_h > 20)
				{
					int sb_x = cx + cw - 8;
					int sb_h = list_h;
					int thumb_h = (visible_rows * sb_h) / total_items;
					int thumb_y;
					if (thumb_h < 16) thumb_h = 16;
					if (thumb_h > sb_h) thumb_h = sb_h;
					thumb_y = list_y + (start * (sb_h - thumb_h)) / (total_items - visible_rows);
					/* Track */
					screen_fb_fill_rect((unsigned int)sb_x, (unsigned int)list_y, 8, (unsigned int)sb_h, 0xDDDDDD);
					/* Thumb */
					screen_fb_fill_rect((unsigned int)sb_x, (unsigned int)thumb_y, 8, (unsigned int)thumb_h, 0x888888);
				}
			}
		}
	}
	else if (win->wtype == GUI_WTYPE_HEXEDIT)
	{
		/* Hex editor: offset | hex bytes | ASCII */
		unsigned long bytes_per_row = 16;
		int vis_rows = ch / (int)fh - 1; /* -1 for status bar */
		int hr;
		if (vis_rows < 1) vis_rows = 1;

		screen_fb_fill_rect((unsigned int)cx, (unsigned int)cy, (unsigned int)cw, (unsigned int)ch, 0x1E1E1E);

		/* Auto-scroll: keep cursor visible */
		{
			unsigned long cursor_row = win->hex_cursor / bytes_per_row;
			if (cursor_row < win->hex_offset / bytes_per_row)
				win->hex_offset = cursor_row * bytes_per_row;
			if (cursor_row >= win->hex_offset / bytes_per_row + (unsigned long)vis_rows)
				win->hex_offset = (cursor_row - (unsigned long)vis_rows + 1) * bytes_per_row;
		}

		for (hr = 0; hr < vis_rows; hr++)
		{
			unsigned long row_off = win->hex_offset + (unsigned long)hr * bytes_per_row;
			int hc;
			int py2 = cy + hr * (int)fh;
			char offbuf[10];

			if (row_off >= win->hex_size && row_off > 0) break;

			/* Offset column (8 hex digits) */
			{
				int di;
				for (di = 7; di >= 0; di--)
				{
					int nib = (int)((row_off >> (di * 4)) & 0xF);
					offbuf[7 - di] = (nib < 10) ? ('0' + nib) : ('A' + nib - 10);
				}
				offbuf[8] = '\0';
			}
			screen_fb_draw_string((unsigned int)cx, (unsigned int)py2, offbuf, 0x888888, 0x1E1E1E);

			/* Hex bytes */
			for (hc = 0; hc < (int)bytes_per_row; hc++)
			{
				unsigned long bi = row_off + (unsigned long)hc;
				int hx = cx + (10 + hc * 3) * (int)fw;
				if (hc >= 8) hx += (int)fw; /* gap between groups */
				if (bi < win->hex_size)
				{
					unsigned char b = win->hex_data[bi];
					char hex[3];
					hex[0] = ((b >> 4) < 10) ? ('0' + (b >> 4)) : ('A' + (b >> 4) - 10);
					hex[1] = ((b & 0xF) < 10) ? ('0' + (b & 0xF)) : ('A' + (b & 0xF) - 10);
					hex[2] = '\0';
					if (bi == win->hex_cursor && idx == gui_focused)
						screen_fb_draw_string((unsigned int)hx, (unsigned int)py2, hex, 0x1E1E1E, 0x00FF00);
					else
						screen_fb_draw_string((unsigned int)hx, (unsigned int)py2, hex, 0x00FF00, 0x1E1E1E);
				}
			}

			/* ASCII column */
			for (hc = 0; hc < (int)bytes_per_row; hc++)
			{
				unsigned long bi = row_off + (unsigned long)hc;
				int ax = cx + (10 + (int)bytes_per_row * 3 + 2 + hc) * (int)fw;
				if (bi < win->hex_size)
				{
					unsigned char b = win->hex_data[bi];
					char ac = (b >= 0x20 && b < 0x7F) ? (char)b : '.';
					if (bi == win->hex_cursor && idx == gui_focused)
						screen_fb_draw_char((unsigned int)ax, (unsigned int)py2, ac, 0x1E1E1E, 0xFFFF00);
					else
						screen_fb_draw_char((unsigned int)ax, (unsigned int)py2, ac, 0xCCCCCC, 0x1E1E1E);
				}
			}
		}

		/* Status bar */
		{
			char status[60];
			int si = 0;
			const char *h = "Offset: 0x";
			while (*h) status[si++] = *h++;
			{
				int di;
				for (di = 7; di >= 0; di--)
				{
					int nib = (int)((win->hex_cursor >> (di * 4)) & 0xF);
					status[si++] = (nib < 10) ? ('0' + nib) : ('A' + nib - 10);
				}
			}
			{ const char *s2 = " ^S=Save"; while (*s2 && si < 58) status[si++] = *s2++; }
			if (win->editor_modified) { status[si++] = ' '; status[si++] = '*'; }
			status[si] = '\0';
			screen_fb_fill_rect((unsigned int)cx, (unsigned int)(cy + ch - (int)fh),
				(unsigned int)cw, fh, 0x333333);
			screen_fb_draw_string((unsigned int)cx, (unsigned int)(cy + ch - (int)fh),
				status, 0x00FF00, 0x333333);
		}
	}
	else
	{
		/* Terminal window — original rendering */
		screen_fb_fill_rect((unsigned int)cx, (unsigned int)cy, (unsigned int)cw, (unsigned int)ch, GUI_COL_WINBG);

		/* A window that is too low for all rows shows the last ones, so that
		   the prompt stays visible. */
		int first = win->text_row + 1 - ch / (int)fh;
		if (first < 0) first = 0;

		/* Render terminal text */
		for (r = first; r < win->text_rows; r++)
		{
			for (c = 0; c < win->text_cols; c++)
			{
				int offset = r * win->text_cols + c;
				char ch_char = win->text[offset];
				unsigned char attr = win->attrs[offset];
				unsigned int fg, bg;
				if (ch_char == '\0') ch_char = ' ';
				fg = 0xAAAAAAU;
				bg = GUI_COL_WINBG;
				{
					static const unsigned int pal[16] = {
						0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
						0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
						0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
						0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
					};
					fg = pal[attr & 0x0F];
					bg = pal[(attr >> 4) & 0x0F];
					if (bg == 0x000000) bg = GUI_COL_WINBG;
				}
				screen_fb_draw_char((unsigned int)(cx + c * (int)fw), (unsigned int)(cy + (r - first) * (int)fh), ch_char, fg, bg);
			}
		}

		/* Text cursor */
		if (idx == gui_focused && win->text_row < win->text_rows && win->text_col < win->text_cols)
		{
			unsigned int cur_x = (unsigned int)(cx + win->text_col * (int)fw);
			unsigned int cur_y = (unsigned int)(cy + (win->text_row - first) * (int)fh + (int)fh - 2);
			screen_fb_fill_rect(cur_x, cur_y, fw, 2, 0xCCCCCC);
		}
	}

	screen_fb_reset_clip();

	/* Resize grip (bottom-right corner triangle) */
	{
		int gx = win->x + win->w - GUI_RESIZE_HANDLE;
		int gy = win->y + win->h - GUI_RESIZE_HANDLE;
		int gi;
		for (gi = 0; gi < GUI_RESIZE_HANDLE; gi++)
		{
			int line_start = GUI_RESIZE_HANDLE - gi;
			screen_fb_fill_rect((unsigned int)(gx + line_start), (unsigned int)(gy + gi),
				(unsigned int)gi, 1, 0x888888);
		}
	}
}

static void gui_redraw_all(void)
{
	int i;
	gui_draw_desktop();
	gui_draw_taskbar_items();
	gui_draw_taskbar_clock();
	for (i = 0; i < gui_window_count; i++)
		gui_draw_window(i);
	if (gui_start_menu_open)
		gui_draw_start_menu();
	gui_draw_cursor(gui_mouse_x, gui_mouse_y);
}

/* Keep a window on the screen and above the taskbar. */
static void gui_keep_on_desktop(struct gui_window *win)
{
	int sw = (int)screen_fb_width();
	int desk_h = (int)screen_fb_height() - GUI_TASKBAR_H;
	if (win->w > sw) win->w = sw;
	if (win->h > desk_h) win->h = desk_h;
	if (win->x + win->w > sw) win->x = sw - win->w;
	if (win->y + win->h > desk_h) win->y = desk_h - win->h;
	if (win->x < 0) win->x = 0;
	if (win->y < 0) win->y = 0;
}

/* Add the window that was filled in at gui_windows[gui_window_count] on top
   of the others. Returns its index. */
static int gui_add_window(struct gui_window *win)
{
	int i, tries;
	win->order = gui_next_order++;
	gui_keep_on_desktop(win);
	/* Not exactly over another window, which would hide that one */
	for (tries = 0; tries < 2 * GUI_MAX_WINDOWS; tries++)
	{
		int x = win->x, y = win->y;
		for (i = 0; i < gui_window_count; i++)
			if (!gui_windows[i].minimized && gui_windows[i].x == x && gui_windows[i].y == y) break;
		if (i == gui_window_count) break;
		win->x += 24;
		win->y += 24;
		gui_keep_on_desktop(win);
		/* At the edge, go on from the other side */
		if (win->x != x + 24) win->x = 0;
		if (win->y != y + 24) win->y = 0;
	}
	gui_focused = gui_window_count;
	gui_window_count++;
	return gui_focused;
}

/* Put a window on top of the others and give it the keyboard. Windows are
   drawn in the order of gui_windows, so its index changes: returns the new
   one. */
static int gui_raise_window(int widx)
{
	static struct gui_window moving;
	int i;
	if (widx < 0 || widx >= gui_window_count) return -1;
	if (widx != gui_window_count - 1)
	{
		moving = gui_windows[widx];
		for (i = widx; i < gui_window_count - 1; i++)
			gui_windows[i] = gui_windows[i + 1];
		gui_windows[gui_window_count - 1] = moving;
	}
	gui_focused = gui_window_count - 1;
	gui_windows[gui_focused].minimized = 0;
	return gui_focused;
}

/* Give the keyboard to the topmost window that is not minimized. */
static void gui_focus_top(void)
{
	int i = gui_window_count - 1;
	while (i >= 0 && gui_windows[i].minimized) i--;
	gui_focused = i;
}

/* Create a terminal window centered on screen */
static int gui_create_terminal_window(void)
{
	struct gui_window *win;
	unsigned int sw, sh, fw, fh;
	int ww, wh, i;

	if (gui_window_count >= GUI_MAX_WINDOWS) return -1;

	fw = screen_fb_font_w();
	fh = screen_fb_cell_h();
	sw = screen_fb_width();
	sh = screen_fb_height();

	win = &gui_windows[gui_window_count];
	for (i = 0; i < GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS; i++)
	{
		win->text[i] = ' ';
		win->attrs[i] = 0x0F;
	}
	win->text_cols = GUI_WIN_TEXT_COLS;
	win->text_rows = GUI_WIN_TEXT_ROWS;
	/* Compute pixel size from text grid */
	ww = (int)(win->text_cols * (int)fw + GUI_BORDER_W * 2);
	wh = (int)(win->text_rows * (int)fh + GUI_BORDER_W * 2 + GUI_TITLEBAR_H);
	win->w = ww;
	win->h = wh;
	win->x = ((int)sw - ww) / 2;
	win->y = ((int)(sh - GUI_TASKBAR_H) - wh) / 2;
	if (win->y < 0) win->y = 0;
	win->visible = 1;
	win->minimized = 0;
	win->wtype = GUI_WTYPE_TERMINAL;
	win->text_col = 0;
	win->text_row = 0;
	win->scroll_offset = 0;
	gui_line_reset(win);

	{
		const char *t = "Terminal";
		int ti = 0;
		while (t[ti] && ti < 31) { win->title[ti] = t[ti]; ti++; }
		win->title[ti] = '\0';
	}

	return gui_add_window(win);
}

/* ── Custom theme saving/loading ──────────────────────────────────── */
/* Theme file format: one theme per line, 20 hex fields separated by spaces.
   First field is the name (up to 19 chars, underscores for spaces). */

/* GUI config files live in /desktop on the FAT disk when one is mounted,
   otherwise in RAMFS. Both paths create /desktop first if it is missing. */
static int gui_cfg_write(const char *path, const unsigned char *data, unsigned long len)
{
	if (fat_mode_active())
	{
		char resolved[128];
		if (fat_resolve_path("/desktop", resolved, sizeof(resolved)) == 0)
			fat32_mkdir_path(resolved);
		if (fat_resolve_path(path, resolved, sizeof(resolved)) != 0) return -1;
		return fat32_write_file_path(resolved, data, len);
	}
	fs_mkdir("/desktop");
	return fs_write_file(path, data, len);
}

static int gui_cfg_read(const char *path, unsigned char *out, unsigned long cap, unsigned long *out_size)
{
	if (fat_mode_active())
	{
		char resolved[128];
		if (fat_resolve_path(path, resolved, sizeof(resolved)) != 0) return -1;
		return fat32_read_file_path(resolved, out, cap, out_size);
	}
	return fs_read_file(path, out, cap, out_size);
}

static void gui_save_theme_index(int idx)
{
	char tbuf[12];
	int tp = 0;
	if (idx < 0) idx = 0;
	if (idx == 0) tbuf[tp++] = '0';
	else
	{
		char tmp[12];
		int tn = 0;
		while (idx > 0) { tmp[tn++] = (char)('0' + (idx % 10)); idx /= 10; }
		while (tn > 0) tbuf[tp++] = tmp[--tn];
	}
	tbuf[tp] = 0;
	gui_cfg_write("/desktop/guitheme.cfg", (const unsigned char *)tbuf, (unsigned long)tp);
}

static void gui_save_custom_themes(void)
{
	static char tbuf[1024];
	int len = 0;
	int i;
	for (i = GUI_BUILTIN_THEMES; i < GUI_THEME_COUNT; i++)
	{
		struct gui_theme *t = &gui_themes[i];
		int j;
		const char *n;
		if (!t->name) continue;
		/* Write name */
		n = t->name;
		while (*n && len < 980) { tbuf[len++] = (*n == ' ') ? '_' : *n; n++; }
		tbuf[len++] = ' ';
		/* Write 19 color values as hex */
		{
			unsigned int vals[19];
			vals[0] = t->desktop; vals[1] = t->taskbar; vals[2] = t->task_text;
			vals[3] = t->titlebar; vals[4] = t->title_inac; vals[5] = t->title_text;
			vals[6] = t->border; vals[7] = t->winbg; vals[8] = t->close_bg;
			vals[9] = t->close_fg; vals[10] = t->cursor; vals[11] = t->cursor_brd;
			vals[12] = t->start_bg; vals[13] = t->start_fg; vals[14] = t->clock_fg;
			vals[15] = t->menu_bg; vals[16] = t->menu_hl; vals[17] = t->menu_text;
			vals[18] = t->menu_sep;
			for (j = 0; j < 19 && len < 990; j++)
			{
				unsigned int v = vals[j];
				int ni;
				for (ni = 5; ni >= 0; ni--)
				{
					int d = (v >> (ni * 4)) & 0xF;
					tbuf[len++] = (char)(d < 10 ? '0' + d : 'A' + d - 10);
				}
				tbuf[len++] = (j < 18) ? ' ' : '\n';
			}
		}
	}
	if (len > 0)
	{
		gui_cfg_write("/desktop/themes.cfg", (const unsigned char *)tbuf, (unsigned long)len);
	}
}

static unsigned int gui_parse_hex6(const char *s)
{
	unsigned int v = 0;
	int i;
	for (i = 0; i < 6; i++)
	{
		char c = s[i];
		int d = 0;
		if (c >= '0' && c <= '9') d = c - '0';
		else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
		v = (v << 4) | d;
	}
	return v;
}

static void gui_load_custom_themes(void)
{
	static unsigned char fbuf[1024];
	unsigned long fsize = 0;
	int ok = 0;
	if (gui_cfg_read("/desktop/themes.cfg", fbuf, sizeof(fbuf) - 1, &fsize) == 0) ok = 1;
	if (!ok || fsize == 0) return;
	fbuf[fsize] = 0;
	/* Parse lines */
	{
		int pos = 0;
		int slot = GUI_BUILTIN_THEMES;
		while (pos < (int)fsize && slot < GUI_THEME_COUNT)
		{
			static char name_buf[4][20]; /* static names for custom theme slots */
			char *nb = name_buf[slot - GUI_BUILTIN_THEMES];
			int ni = 0;
			unsigned int vals[19];
			int vi = 0;
			/* Read name */
			while (pos < (int)fsize && fbuf[pos] != ' ' && fbuf[pos] != '\n' && ni < 19)
			{
				nb[ni++] = (fbuf[pos] == '_') ? ' ' : (char)fbuf[pos];
				pos++;
			}
			nb[ni] = '\0';
			if (pos < (int)fsize && fbuf[pos] == ' ') pos++;
			/* Read 19 hex values */
			while (vi < 19 && pos + 5 < (int)fsize)
			{
				vals[vi++] = gui_parse_hex6((const char *)&fbuf[pos]);
				pos += 6;
				if (pos < (int)fsize && (fbuf[pos] == ' ' || fbuf[pos] == '\n')) pos++;
			}
			/* Skip to next line */
			while (pos < (int)fsize && fbuf[pos] != '\n') pos++;
			if (pos < (int)fsize) pos++;
			if (vi == 19 && ni > 0)
			{
				struct gui_theme *t = &gui_themes[slot];
				t->name = nb;
				t->desktop = vals[0]; t->taskbar = vals[1]; t->task_text = vals[2];
				t->titlebar = vals[3]; t->title_inac = vals[4]; t->title_text = vals[5];
				t->border = vals[6]; t->winbg = vals[7]; t->close_bg = vals[8];
				t->close_fg = vals[9]; t->cursor = vals[10]; t->cursor_brd = vals[11];
				t->start_bg = vals[12]; t->start_fg = vals[13]; t->clock_fg = vals[14];
				t->menu_bg = vals[15]; t->menu_hl = vals[16]; t->menu_text = vals[17];
				t->menu_sep = vals[18];
				slot++;
			}
		}
	}
}

/* Create a Paint window */
static int gui_create_paint_window(void)
{
	struct gui_window *win;
	unsigned int sw, sh;
	int ww, wh, i;

	/* All Paint windows would share one picture, so show the open one */
	for (i = 0; i < gui_window_count; i++)
		if (gui_windows[i].wtype == GUI_WTYPE_PAINT) return gui_raise_window(i);

	if (gui_window_count >= GUI_MAX_WINDOWS) return -1;

	sw = screen_fb_width();
	sh = screen_fb_height();

	win = &gui_windows[gui_window_count];

	/* 500x350 canvas area + toolbar + palette bar */
	ww = 504; /* 500 + 2*border */
	wh = 350 + GUI_TITLEBAR_H + GUI_PAINT_TOOLBAR_H + GUI_PAINT_PALETTE_H + GUI_BORDER_W * 2;
	win->w = ww;
	win->h = wh;
	win->x = ((int)sw - ww) / 2 + 40;
	win->y = ((int)(sh - GUI_TASKBAR_H) - wh) / 2;
	if (win->y < 0) win->y = 0;
	win->visible = 1;
	win->minimized = 0;
	win->wtype = GUI_WTYPE_PAINT;
	win->text_col = 0;
	win->text_row = 0;
	win->text_cols = 500;
	win->text_rows = 350;
	win->scroll_offset = 0;
	win->paint_color = 0x000000;
	win->paint_drawing = 0;
	win->paint_tool = GUI_PAINT_TOOL_BRUSH;
	win->paint_brush_size = 2;
	win->paint_line_x0 = 0;
	win->paint_line_y0 = 0;
	win->paint_line_x1 = 0;
	win->paint_line_y1 = 0;

	/* Clear the shared pixel buffer */
	gui_paint_buf_clear();

	{
		const char *t = "Paint";
		int ti = 0;
		while (t[ti] && ti < 31) { win->title[ti] = t[ti]; ti++; }
		win->title[ti] = '\0';
	}

	return gui_add_window(win);
}

/* Create a Text Editor window */
static int gui_create_editor_window(void)
{
	struct gui_window *win;
	unsigned int sw, sh, fw, fh;
	int ww, wh, i;

	if (gui_window_count >= GUI_MAX_WINDOWS) return -1;

	fw = screen_fb_font_w();
	fh = screen_fb_cell_h();
	sw = screen_fb_width();
	sh = screen_fb_height();

	win = &gui_windows[gui_window_count];
	for (i = 0; i < GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS; i++)
	{
		win->text[i] = ' ';
		win->attrs[i] = 0x1F; /* white on blue (classic editor look) */
	}
	win->text_cols = GUI_WIN_TEXT_COLS;
	win->text_rows = GUI_WIN_TEXT_ROWS;
	ww = (int)(win->text_cols * (int)fw + GUI_BORDER_W * 2);
	wh = (int)(win->text_rows * (int)fh + GUI_BORDER_W * 2 + GUI_TITLEBAR_H);
	win->w = ww;
	win->h = wh;
	win->x = ((int)sw - ww) / 2 - 40;
	win->y = ((int)(sh - GUI_TASKBAR_H) - wh) / 2 + 20;
	if (win->y < 0) win->y = 0;
	win->visible = 1;
	win->minimized = 0;
	win->wtype = GUI_WTYPE_EDITOR;
	win->text_col = 0;
	win->text_row = 0;
	win->scroll_offset = 0;
	win->editor_modified = 0;

	{
		const char *t = "Editor";
		int ti = 0;
		while (t[ti] && ti < 31) { win->title[ti] = t[ti]; ti++; }
		win->title[ti] = '\0';
	}

	return gui_add_window(win);
}

/* ── Hex Editor ──────────────────────────────────────────────────── */

static int gui_create_hexedit_window(void)
{
	struct gui_window *win;
	unsigned int sw, sh, fw, fh;
	int ww, wh, i;

	if (gui_window_count >= GUI_MAX_WINDOWS) return -1;

	fw = screen_fb_font_w();
	fh = screen_fb_cell_h();
	sw = screen_fb_width();
	sh = screen_fb_height();

	win = &gui_windows[gui_window_count];
	for (i = 0; i < GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS; i++)
	{
		win->text[i] = ' ';
		win->attrs[i] = 0x0F;
	}
	win->text_cols = GUI_WIN_TEXT_COLS;
	win->text_rows = GUI_WIN_TEXT_ROWS;
	/* Wider window for hex: offset(9) + hex(48) + gap(2) + ascii(16) + margins ~= 76 chars */
	ww = (int)(76 * (int)fw + GUI_BORDER_W * 2);
	wh = (int)(win->text_rows * (int)fh + GUI_BORDER_W * 2 + GUI_TITLEBAR_H);
	win->w = ww;
	win->h = wh;
	win->x = ((int)sw - ww) / 2 + 20;
	win->y = ((int)(sh - GUI_TASKBAR_H) - wh) / 2 - 10;
	if (win->y < 0) win->y = 0;
	win->visible = 1;
	win->minimized = 0;
	win->wtype = GUI_WTYPE_HEXEDIT;
	win->text_col = 0;
	win->text_row = 0;
	win->scroll_offset = 0;
	win->editor_modified = 0;
	win->filepath[0] = '\0';
	win->hex_size = 0;
	win->hex_offset = 0;
	win->hex_cursor = 0;
	win->hex_nibble = 0;
	for (i = 0; i < GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS; i++)
		win->hex_data[i] = 0;

	{
		const char *t = "Hex Editor";
		int ti = 0;
		while (t[ti] && ti < 31) { win->title[ti] = t[ti]; ti++; }
		win->title[ti] = '\0';
	}

	return gui_add_window(win);
}

static void gui_hexedit_open_file(int widx, const char *path)
{
	struct gui_window *win;
	unsigned long size = 0;
	int ok = 0;
	int pi;

	if (widx < 0 || widx >= gui_window_count) return;
	win = &gui_windows[widx];

	/* Read the file into hex_data */
	if (fat_mode_active())
	{
		char resolved[128];
		if (fat_resolve_path(path, resolved, sizeof(resolved)) == 0)
		{
			if (fat32_read_file_path(resolved, win->hex_data,
				sizeof(win->hex_data), &size) == 0)
				ok = 1;
		}
	}
	else
	{
		if (fs_read_file(path, win->hex_data, sizeof(win->hex_data), &size) == 0)
			ok = 1;
	}

	if (!ok) return;
	win->hex_size = size;
	win->hex_offset = 0;
	win->hex_cursor = 0;
	win->hex_nibble = 0;
	win->editor_modified = 0;

	/* Store filepath */
	pi = 0;
	while (path[pi] && pi + 1 < 128) { win->filepath[pi] = path[pi]; pi++; }
	win->filepath[pi] = '\0';

	/* Update title */
	{
		int ti = 0;
		const char *pre = "Hex: ";
		while (pre[ti] && ti < 24) { win->title[ti] = pre[ti]; ti++; }
		{
			int last_slash = -1;
			pi = 0;
			while (path[pi]) { if (path[pi] == '/') last_slash = pi; pi++; }
			pi = (last_slash >= 0) ? last_slash + 1 : 0;
			while (path[pi] && ti < 31) { win->title[ti++] = path[pi++]; }
		}
		win->title[ti] = '\0';
	}
}

/* ── File Explorer ───────────────────────────────────────────────── */

/* Refresh the directory listing of an explorer window */
static void gui_explorer_refresh(struct gui_window *win)
{
	int count = 0;
	int i;

	win->explorer_count = 0;
	win->explorer_selected = 0;
	win->explorer_scroll = 0;

	if (fat_mode_active())
	{
		char fat_names[64][40];
		int fat_count = 0;
		if (fat32_ls_path(win->filepath, fat_names, 64, &fat_count) == 0)
		{
			for (i = 0; i < fat_count && count < GUI_EXPLORER_MAX; i++)
			{
				int is_dir = 0;
				unsigned long sz = 0;
				char child[128];
				unsigned long ci = 0, k;
				/* Build child path */
				for (k = 0; win->filepath[k] && ci + 1 < sizeof(child); k++) child[ci++] = win->filepath[k];
				if (ci > 0 && child[ci - 1] != '/') child[ci++] = '/';
				for (k = 0; fat_names[i][k] && ci + 1 < sizeof(child); k++) child[ci++] = fat_names[i][k];
				child[ci] = '\0';
				fat32_stat_path(child, &is_dir, &sz);
				{
					int ni = 0;
					while (fat_names[i][ni] && ni + 1 < GUI_EXPLORER_NAME)
					{
						win->explorer_names[count][ni] = fat_names[i][ni];
						ni++;
					}
					win->explorer_names[count][ni] = '\0';
				}
				win->explorer_types[count] = is_dir ? 1 : 0;
				count++;
			}
		}
	}
	else
	{
		char names[FS_MAX_LIST][FS_NAME_MAX + 2];
		int types[FS_MAX_LIST];
		int fs_count = 0;
		if (fs_ls(win->filepath[0] == '\0' ? (void *)0 : win->filepath, names, types, FS_MAX_LIST, &fs_count) == 0)
		{
			for (i = 0; i < fs_count && count < GUI_EXPLORER_MAX; i++)
			{
				int ni = 0;
				while (names[i][ni] && ni + 1 < GUI_EXPLORER_NAME)
				{
					win->explorer_names[count][ni] = names[i][ni];
					ni++;
				}
				win->explorer_names[count][ni] = '\0';
				win->explorer_types[count] = types[i] ? 1 : 0;
				count++;
			}
		}
	}
	win->explorer_count = count;

	/* Update title to show current path */
	{
		int ti = 0;
		const char *pre = "Files: ";
		while (pre[ti] && ti < 24) { win->title[ti] = pre[ti]; ti++; }
		{
			int pi = 0;
			while (win->filepath[pi] && ti < 31) { win->title[ti++] = win->filepath[pi++]; }
		}
		win->title[ti] = '\0';
	}
}

static int gui_create_explorer_window(void)
{
	struct gui_window *win;
	unsigned int sw, sh, fh;
	int ww, wh;

	if (gui_window_count >= GUI_MAX_WINDOWS) return -1;

	fh = screen_fb_cell_h();
	sw = screen_fb_width();
	sh = screen_fb_height();

	win = &gui_windows[gui_window_count];

	ww = 300;
	wh = (int)(20 * GUI_EXPLORER_ITEM_H + GUI_TITLEBAR_H + GUI_BORDER_W * 2 + (int)fh);
	if (wh > (int)(sh - GUI_TASKBAR_H - 40)) wh = (int)(sh - GUI_TASKBAR_H - 40);
	win->w = ww;
	win->h = wh;
	win->x = ((int)sw - ww) / 2 - 60;
	win->y = ((int)(sh - GUI_TASKBAR_H) - wh) / 2;
	if (win->y < 0) win->y = 0;
	win->visible = 1;
	win->minimized = 0;
	win->wtype = GUI_WTYPE_EXPLORER;
	win->text_col = 0;
	win->text_row = 0;
	win->text_cols = 0;
	win->text_rows = 0;
	win->scroll_offset = 0;
	win->explorer_count = 0;
	win->explorer_selected = 0;
	win->explorer_scroll = 0;

	/* Set initial path */
	if (fat_mode_active())
	{
		int pi = 0;
		while (fat_cwd[pi] && pi + 1 < 128) { win->filepath[pi] = fat_cwd[pi]; pi++; }
		win->filepath[pi] = '\0';
	}
	else
	{
		fs_get_pwd(win->filepath, sizeof(win->filepath));
	}

	gui_explorer_refresh(win);

	return gui_add_window(win);
}

/* ── Editor file loading ─────────────────────────────────────────── */

static void gui_editor_open_file(int widx, const char *path)
{
	struct gui_window *win;
	unsigned char data[GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS];
	unsigned long size = 0;
	int ok = 0;
	int i;
	unsigned long di;

	if (widx < 0 || widx >= gui_window_count) return;
	win = &gui_windows[widx];

	/* Read the file */
	if (fat_mode_active())
	{
		char resolved[128];
		if (fat_resolve_path(path, resolved, sizeof(resolved)) == 0)
		{
			if (fat32_read_file_path(resolved, data, sizeof(data) - 1, &size) == 0)
				ok = 1;
		}
	}
	else
	{
		if (fs_read_file(path, data, sizeof(data) - 1, &size) == 0)
			ok = 1;
	}

	if (!ok) return;

	/* Clear buffer */
	for (i = 0; i < GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS; i++)
	{
		win->text[i] = ' ';
		win->attrs[i] = 0x1F;
	}

	/* Load file content into text grid */
	{
		int row = 0, col = 0;
		for (di = 0; di < size && row < win->text_rows - 1; di++)
		{
			char ch = (char)data[di];
			if (ch == '\n')
			{
				row++;
				col = 0;
			}
			else if (ch == '\r')
			{
				continue; /* skip CR */
			}
			else if (ch == '\t')
			{
				int spaces = 4 - (col % 4);
				while (spaces-- > 0 && col < win->text_cols)
				{
					win->text[row * win->text_cols + col] = ' ';
					col++;
				}
			}
			else
			{
				if (col < win->text_cols)
				{
					win->text[row * win->text_cols + col] = (ch >= 0x20 && ch < 0x7F) ? ch : '.';
					col++;
				}
			}
		}
	}

	win->text_col = 0;
	win->text_row = 0;
	win->editor_modified = 0;

	/* Store filepath */
	{
		int pi = 0;
		while (path[pi] && pi + 1 < 128) { win->filepath[pi] = path[pi]; pi++; }
		win->filepath[pi] = '\0';
	}

	/* Update title */
	{
		int ti = 0;
		const char *pre = "Edit: ";
		while (pre[ti] && ti < 24) { win->title[ti] = pre[ti]; ti++; }
		{
			/* Show just the filename portion */
			int last_slash = -1, pi = 0;
			while (path[pi]) { if (path[pi] == '/') last_slash = pi; pi++; }
			pi = (last_slash >= 0) ? last_slash + 1 : 0;
			while (path[pi] && ti < 31) { win->title[ti++] = path[pi++]; }
		}
		win->title[ti] = '\0';
	}
}

/* Forward declarations for GUI terminal helpers used by explorer open */
static void gui_win_putc(int widx, char c);
static void gui_win_write(int widx, const char *s);
static void gui_win_write_line(int widx, const char *s);

/* Open a file from the explorer based on its extension */
static void gui_explorer_open_selected(struct gui_window *win)
{
	char full_path[128];
	unsigned long pi = 0, ni = 0;
	const char *name;
	int is_dir;

	if (win->explorer_selected < 0 || win->explorer_selected >= win->explorer_count) return;

	name = win->explorer_names[win->explorer_selected];
	is_dir = win->explorer_types[win->explorer_selected];

	/* Build full path */
	while (win->filepath[pi] && pi + 1 < sizeof(full_path)) { full_path[pi] = win->filepath[pi]; pi++; }
	if (pi > 0 && full_path[pi - 1] != '/') full_path[pi++] = '/';
	while (name[ni] && pi + 1 < sizeof(full_path)) full_path[pi++] = name[ni++];
	full_path[pi] = '\0';

	if (is_dir)
	{
		/* Navigate into directory */
		unsigned long ci = 0;
		while (full_path[ci] && ci + 1 < sizeof(win->filepath)) { win->filepath[ci] = full_path[ci]; ci++; }
		win->filepath[ci] = '\0';
		gui_explorer_refresh(win);
		return;
	}

	/* Check extension */
	{
		int len = 0;
		while (name[len]) len++;

		/* .elf → exec */
		if (len > 4 &&
		    name[len-4] == '.' &&
		    (name[len-3] == 'e' || name[len-3] == 'E') &&
		    (name[len-2] == 'l' || name[len-2] == 'L') &&
		    (name[len-1] == 'f' || name[len-1] == 'F'))
		{
			cmd_exec(full_path);
			return;
		}

		/* .bin, .o → open in hex editor */
		if ((len > 4 &&
		     name[len-4] == '.' &&
		     (name[len-3] == 'b' || name[len-3] == 'B') &&
		     (name[len-2] == 'i' || name[len-2] == 'I') &&
		     (name[len-1] == 'n' || name[len-1] == 'N')) ||
		    (len > 2 &&
		     name[len-2] == '.' &&
		     (name[len-1] == 'o' || name[len-1] == 'O')))
		{
			int widx = gui_create_hexedit_window();
			if (widx >= 0)
				gui_hexedit_open_file(widx, full_path);
			return;
		}

		/* .sh → run shell script in a new terminal window */
		if (len > 3 &&
		    name[len-3] == '.' &&
		    (name[len-2] == 's' || name[len-2] == 'S') &&
		    (name[len-1] == 'h' || name[len-1] == 'H'))
		{
			int widx = gui_create_terminal_window();
			if (widx >= 0)
			{
				gui_win_write(widx, "Running: ");
				gui_win_write_line(widx, full_path);
				/* Execute via run command */
				{
					unsigned long ki = 0;
					const char *pre = "run ";
					while (pre[ki]) { input_buffer[ki] = pre[ki]; ki++; }
					{
						unsigned long fi = 0;
						while (full_path[fi] && ki + 1 < INPUT_BUFFER_SIZE) { input_buffer[ki++] = full_path[fi++]; }
					}
					input_buffer[ki] = '\0';
					input_length = ki;
					gui_run_command(widx);
				}
				gui_win_write(widx, "> ");
			}
			return;
		}

		/* .bas, .basic → run BASIC program in a new terminal window */
		if ((len > 4 &&
		     name[len-4] == '.' &&
		     (name[len-3] == 'b' || name[len-3] == 'B') &&
		     (name[len-2] == 'a' || name[len-2] == 'A') &&
		     (name[len-1] == 's' || name[len-1] == 'S')) ||
		    (len > 6 &&
		     name[len-6] == '.' &&
		     (name[len-5] == 'b' || name[len-5] == 'B') &&
		     (name[len-4] == 'a' || name[len-4] == 'A') &&
		     (name[len-3] == 's' || name[len-3] == 'S') &&
		     (name[len-2] == 'i' || name[len-2] == 'I') &&
		     (name[len-1] == 'c' || name[len-1] == 'C')))
		{
			int widx = gui_create_terminal_window();
			if (widx >= 0)
			{
				gui_win_write(widx, "Running BASIC: ");
				gui_win_write_line(widx, full_path);
				/* Execute via basic command */
				{
					unsigned long ki = 0;
					const char *pre = "basic ";
					while (pre[ki]) { input_buffer[ki] = pre[ki]; ki++; }
					{
						unsigned long fi = 0;
						while (full_path[fi] && ki + 1 < INPUT_BUFFER_SIZE) { input_buffer[ki++] = full_path[fi++]; }
					}
					input_buffer[ki] = '\0';
					input_length = ki;
					gui_run_command(widx);
				}
				gui_win_write(widx, "> ");
			}
			return;
		}

		/* Default: open in editor */
		{
			int widx = gui_create_editor_window();
			if (widx >= 0)
				gui_editor_open_file(widx, full_path);
		}
	}
}

/* Navigate up one directory in explorer */
static void gui_explorer_go_up(struct gui_window *win)
{
	int len = 0;
	while (win->filepath[len]) len++;
	/* Remove trailing slash */
	if (len > 1 && win->filepath[len - 1] == '/') len--;
	/* Find last slash */
	while (len > 0 && win->filepath[len - 1] != '/') len--;
	if (len <= 0) { win->filepath[0] = '/'; win->filepath[1] = '\0'; }
	else { win->filepath[len] = '\0'; }
	gui_explorer_refresh(win);
}

#define GUI_MENU_ITEM_H    26
#define GUI_MENU_W        160
#define GUI_MENU_ITEMS      8

static const char *gui_menu_labels[GUI_MENU_ITEMS] = {
	"Terminal", "Paint", "Editor", "Files", "Hex Edit", "Theme       >", "---", "Exit GUI"
};

static int gui_theme_valid_count(void);

/* Top of the theme submenu: its bottom lines up with the bottom of the
   Start menu, so all themes stay on screen above the taskbar. */
static int gui_theme_menu_top(void)
{
	unsigned int sh = screen_fb_height();
	int bottom = (int)sh - GUI_TASKBAR_H;
	int smh = gui_theme_valid_count() * GUI_MENU_ITEM_H + 4;
	int top = bottom - smh;
	if (top < 0) top = 0;
	return top;
}

/* Count how many themes are valid (have a non-null name) */
static int gui_theme_valid_count(void)
{
	int i, c = 0;
	for (i = 0; i < GUI_THEME_COUNT; i++)
		if (gui_themes[i].name) c++;
	return c;
}

static void gui_draw_start_menu(void)
{
	unsigned int sh = screen_fb_height();
	int mx = 6; /* aligned with start button */
	int my = (int)sh - GUI_TASKBAR_H - GUI_MENU_ITEMS * GUI_MENU_ITEM_H - 4;
	int i;
	unsigned int fh = screen_fb_cell_h();

	/* Background */
	screen_fb_fill_rect((unsigned int)mx, (unsigned int)my,
		GUI_MENU_W, (unsigned int)(GUI_MENU_ITEMS * GUI_MENU_ITEM_H + 4), GUI_COL_MENU_BG);

	/* Border top */
	screen_fb_fill_rect((unsigned int)mx, (unsigned int)my, GUI_MENU_W, 2, GUI_COL_MENU_HL);

	for (i = 0; i < GUI_MENU_ITEMS; i++)
	{
		int iy = my + 2 + i * GUI_MENU_ITEM_H;
		if (gui_menu_labels[i][0] == '-')
		{
			/* Separator */
			screen_fb_fill_rect((unsigned int)(mx + 8), (unsigned int)(iy + GUI_MENU_ITEM_H / 2),
				(unsigned int)(GUI_MENU_W - 16), 1, GUI_COL_MENU_SEP);
		}
		else
		{
			int hovering = (gui_mouse_x >= mx && gui_mouse_x < mx + GUI_MENU_W &&
			    gui_mouse_y >= iy && gui_mouse_y < iy + GUI_MENU_ITEM_H);
			if (hovering)
			{
				screen_fb_fill_rect((unsigned int)mx, (unsigned int)iy,
					GUI_MENU_W, GUI_MENU_ITEM_H, GUI_COL_MENU_HL);
			}
			{
				unsigned int item_bg = hovering ? GUI_COL_MENU_HL : GUI_COL_MENU_BG;
				screen_fb_draw_string((unsigned int)(mx + 12),
					(unsigned int)(iy + (GUI_MENU_ITEM_H - fh) / 2),
					gui_menu_labels[i], gui_readable(GUI_COL_MENU_TEXT, item_bg), item_bg);
			}

			/* Auto-open/close theme submenu on hover */
			if (i == 5) /* Theme item */
			{
				if (hovering)
					gui_theme_menu_open = 1;
			}
		}
	}

	/* ── Theme submenu (right of main menu) ── */
	if (gui_theme_menu_open)
	{
		int tc = gui_theme_valid_count();
		int smx = mx + GUI_MENU_W + 2;
		int smy = gui_theme_menu_top();
		int smh = tc * GUI_MENU_ITEM_H + 4;
		int smw = 170;
		int ti;

		screen_fb_fill_rect((unsigned int)smx, (unsigned int)smy,
			(unsigned int)smw, (unsigned int)smh, GUI_COL_MENU_BG);
		screen_fb_fill_rect((unsigned int)smx, (unsigned int)smy,
			(unsigned int)smw, 2, GUI_COL_MENU_HL);

		ti = 0;
		for (i = 0; i < GUI_THEME_COUNT; i++)
		{
			int siy;
			int th_hover;
			if (!gui_themes[i].name) continue;
			siy = smy + 2 + ti * GUI_MENU_ITEM_H;
			th_hover = (gui_mouse_x >= smx && gui_mouse_x < smx + smw &&
			            gui_mouse_y >= siy && gui_mouse_y < siy + GUI_MENU_ITEM_H);
			if (th_hover || i == gui_current_theme)
			{
				screen_fb_fill_rect((unsigned int)smx, (unsigned int)siy,
					(unsigned int)smw, GUI_MENU_ITEM_H,
					th_hover ? GUI_COL_MENU_HL : 0x333355);
			}
			/* Draw color swatch */
			screen_fb_fill_rect((unsigned int)(smx + 6), (unsigned int)(siy + 6),
				12, GUI_MENU_ITEM_H - 12, gui_themes[i].desktop);
			{
				unsigned int item_bg = th_hover ? GUI_COL_MENU_HL :
					(i == gui_current_theme) ? 0x333355 : GUI_COL_MENU_BG;
				screen_fb_draw_string((unsigned int)(smx + 22),
					(unsigned int)(siy + (GUI_MENU_ITEM_H - fh) / 2),
					gui_themes[i].name, gui_readable(GUI_COL_MENU_TEXT, item_bg), item_bg);
			}
			/* Checkmark for active theme */
			if (i == gui_current_theme)
				screen_fb_draw_char((unsigned int)(smx + smw - 16),
					(unsigned int)(siy + (GUI_MENU_ITEM_H - fh) / 2),
					'*', 0x00FF00,
					th_hover ? GUI_COL_MENU_HL : 0x333355);
			ti++;
		}

		/* Close submenu if mouse moves away from both menus */
		if (!(gui_mouse_x >= mx && gui_mouse_x < smx + smw &&
		      gui_mouse_y >= smy && gui_mouse_y < smy + smh + (int)(GUI_MENU_ITEMS * GUI_MENU_ITEM_H)))
		{
			/* Only close if not hovering the "Theme" menu item either */
			int theme_iy = my + 2 + 5 * GUI_MENU_ITEM_H;
			if (!(gui_mouse_x >= mx && gui_mouse_x < mx + GUI_MENU_W &&
			      gui_mouse_y >= theme_iy && gui_mouse_y < theme_iy + GUI_MENU_ITEM_H))
				gui_theme_menu_open = 0;
		}
	}
}

/* Returns menu item index (0-based) if click hits a menu item, or -1 */
static int gui_start_menu_hit(int px, int py)
{
	unsigned int sh = screen_fb_height();
	int mx = 6;
	int my = (int)sh - GUI_TASKBAR_H - GUI_MENU_ITEMS * GUI_MENU_ITEM_H - 4;
	int i;

	if (px < mx || px >= mx + GUI_MENU_W) return -1;
	if (py < my || py >= my + 2 + GUI_MENU_ITEMS * GUI_MENU_ITEM_H) return -1;

	for (i = 0; i < GUI_MENU_ITEMS; i++)
	{
		int iy = my + 2 + i * GUI_MENU_ITEM_H;
		if (py >= iy && py < iy + GUI_MENU_ITEM_H)
		{
			if (gui_menu_labels[i][0] == '-') return -1; /* separator */
			return i;
		}
	}
	return -1;
}

/* Returns theme index if click hits a theme submenu item, or -1 */
static int gui_theme_menu_hit(int px, int py)
{
	unsigned int sh = screen_fb_height();
	int mx = 6;
	int my = (int)sh - GUI_TASKBAR_H - GUI_MENU_ITEMS * GUI_MENU_ITEM_H - 4;
	int smx = mx + GUI_MENU_W + 2;
	int smy = gui_theme_menu_top();
	int smw = 170;
	int ti = 0, i;
	(void)my;
	if (!gui_theme_menu_open) return -1;
	if (px < smx || px >= smx + smw) return -1;

	for (i = 0; i < GUI_THEME_COUNT; i++)
	{
		int siy;
		if (!gui_themes[i].name) continue;
		siy = smy + 2 + ti * GUI_MENU_ITEM_H;
		if (py >= siy && py < siy + GUI_MENU_ITEM_H)
			return i;
		ti++;
	}
	return -1;
}

/* Hit-test for the Start button itself (returns 1 if clicked) */
static int gui_hit_start_button(int px, int py)
{
	unsigned int sh = screen_fb_height();
	int bx = 6;
	int by = (int)sh - GUI_TASKBAR_H + 4;
	int bw = 56;
	int bh = GUI_TASKBAR_H - 8;
	return (px >= bx && px < bx + bw && py >= by && py < by + bh);
}

static void gui_win_scroll(struct gui_window *win)
{
	int i;
	int last = win->text_cols * (win->text_rows - 1);
	for (i = 0; i < last; i++)
	{
		win->text[i] = win->text[i + win->text_cols];
		win->attrs[i] = win->attrs[i + win->text_cols];
	}
	for (i = last; i < last + win->text_cols; i++)
	{
		win->text[i] = ' ';
		win->attrs[i] = terminal_text_color;
	}
}

/* Write a character to the focused terminal window */
static void gui_win_putc_attr(int widx, char c, unsigned char attr)
{
	struct gui_window *win;
	if (widx < 0 || widx >= gui_window_count) return;
	win = &gui_windows[widx];

	if (c == '\n')
	{
		win->text_col = 0;
		win->text_row++;
	}
	else if (c == '\r')
	{
		win->text_col = 0;
	}
	else if (c == '\b')
	{
		if (win->text_col > 0) win->text_col--;
	}
	else
	{
		if (win->text_col >= win->text_cols)
		{
			win->text_col = 0;
			win->text_row++;
		}
		if (win->text_row >= win->text_rows)
		{
			gui_win_scroll(win);
			win->text_row = win->text_rows - 1;
		}
		{
			int off = win->text_row * win->text_cols + win->text_col;
			win->text[off] = c;
			win->attrs[off] = attr;
			win->text_col++;
		}
	}

	/* Handle scroll when past bottom */
	if (win->text_row >= win->text_rows)
	{
		gui_win_scroll(win);
		win->text_row = win->text_rows - 1;
	}
}

/* ── The command line of terminal windows ─────────────────────────── */

static void gui_line_reset(struct gui_window *win)
{
	win->line[0] = '\0';
	win->line_len = 0;
	win->line_pos = 0;
	win->line_start = -1;
	win->line_recall = 0;
}

/* Show the line and put the cursor in it. It had old_len characters before. */
static void gui_line_draw(struct gui_window *win, int old_len)
{
	int i;
	int count = win->line_len > old_len ? win->line_len : old_len;
	int cells = win->text_cols * win->text_rows;
	while (win->line_start + win->line_len >= cells)
	{
		gui_win_scroll(win);
		win->line_start -= win->text_cols;
	}
	for (i = 0; i < count && win->line_start + i < cells; i++)
	{
		win->text[win->line_start + i] = i < win->line_len ? win->line[i] : ' ';
		win->attrs[win->line_start + i] = terminal_text_color;
	}
	win->text_row = (win->line_start + win->line_pos) / win->text_cols;
	win->text_col = (win->line_start + win->line_pos) % win->text_cols;
}

static void gui_line_set(struct gui_window *win, const char *text)
{
	int old_len = win->line_len;
	int i = 0;
	while (text[i] && i < INPUT_BUFFER_SIZE - 2) { win->line[i] = text[i]; i++; }
	win->line[i] = '\0';
	win->line_len = i;
	win->line_pos = i;
	gui_line_draw(win, old_len);
}

/* Up and down: go through the commands that were entered before. */
static void gui_line_recall(struct gui_window *win, int change)
{
	int back = win->line_recall + change;
	const char *text = back > 0 ? terminal_history_entry(back) : win->line_draft;
	if (back < 0 || text == (void *)0) return;
	if (win->line_recall == 0)
	{
		int i;
		for (i = 0; i <= win->line_len; i++) win->line_draft[i] = win->line[i];
	}
	win->line_recall = back;
	gui_line_set(win, text);
}

static void gui_line_delete(struct gui_window *win, int at)
{
	int i;
	if (at < 0 || at >= win->line_len) return;
	for (i = at; i < win->line_len; i++) win->line[i] = win->line[i + 1];
	win->line_len--;
	win->line_pos = at;
	gui_line_draw(win, win->line_len + 1);
}

static void gui_line_insert(struct gui_window *win, char c)
{
	int i;
	if (win->line_len >= INPUT_BUFFER_SIZE - 2) return;
	for (i = win->line_len; i >= win->line_pos; i--) win->line[i + 1] = win->line[i];
	win->line[win->line_pos++] = c;
	win->line_len++;
	gui_line_draw(win, win->line_len - 1);
}

/* Any key but Enter. is_extended: it came after 0xE0, so 0x48 is the arrow up
   and not the 8 of the number pad. */
static void gui_line_key(struct gui_window *win, unsigned char sc, int is_extended)
{
	if (win->line_start < 0) win->line_start = win->text_row * win->text_cols + win->text_col;
	if (sc == 0x0E) gui_line_delete(win, win->line_pos - 1); /* Backspace */
	else if (is_extended && sc != 0x35) /* 0x35: the / of the number pad */
	{
		if (sc == 0x48) gui_line_recall(win, 1);
		else if (sc == 0x50) gui_line_recall(win, -1);
		else if (sc == 0x53) gui_line_delete(win, win->line_pos);
		else
		{
			if (sc == 0x4B && win->line_pos > 0) win->line_pos--;
			else if (sc == 0x4D && win->line_pos < win->line_len) win->line_pos++;
			else if (sc == 0x47) win->line_pos = 0;
			else if (sc == 0x4F) win->line_pos = win->line_len;
			gui_line_draw(win, win->line_len);
		}
	}
	else
	{
		char c = is_extended ? '/' : translate_scancode(sc);
		if (c != '\0') gui_line_insert(win, c);
	}
}

/* Run the command in input_buffer and show its output, with its colors, in
   this terminal window. */
static void gui_run_command(int widx)
{
	static char output[32768];
	static unsigned char output_attrs[32768];
	unsigned char old_text_color = terminal_text_color;
	unsigned long oi;
	terminal_output_capture = 1;
	terminal_output_buf = output;
	terminal_output_buf_size = sizeof(output);
	terminal_output_buf_len = 0;
	terminal_output_attr_buf = output_attrs;
	terminal_output_attr_size = sizeof(output_attrs);
	screen_set_color(terminal_text_color);
	suppress_prompt = 1;
	run_command_dispatch();
	suppress_prompt = 0;
	terminal_output_capture = 0;
	terminal_output_attr_buf = (void *)0;
	terminal_output_attr_size = 0;
	screen_set_color(terminal_text_color);
	/* Commands like 'color text' or 'theme' change the default text colour:
	   recolour what is already in the window so the change shows straight
	   away, like a real console. */
	if (terminal_text_color != old_text_color && widx >= 0 && widx < gui_window_count &&
	    gui_windows[widx].wtype == GUI_WTYPE_TERMINAL)
	{
		struct gui_window *cw = &gui_windows[widx];
		int ai;
		for (ai = 0; ai < cw->text_cols * cw->text_rows; ai++)
			if (cw->attrs[ai] == old_text_color) cw->attrs[ai] = terminal_text_color;
	}
	for (oi = 0; oi < terminal_output_buf_len; oi++)
		gui_win_putc_attr(widx, output[oi], oi < sizeof(output_attrs) ? output_attrs[oi] : terminal_text_color);
	terminal_output_buf = (void *)0;
	terminal_output_buf_len = 0;
}

static void gui_win_putc(int widx, char c)
{
	gui_win_putc_attr(widx, c, terminal_text_color);
}

static void gui_win_write(int widx, const char *s)
{
	while (*s) { gui_win_putc(widx, *s); s++; }
}

static void gui_win_write_line(int widx, const char *s)
{
	gui_win_write(widx, s);
	gui_win_putc(widx, '\n');
}

/* Hit-test: returns window index at pixel (px,py) or -1 */
static int gui_hit_test(int px, int py)
{
	int i;
	/* Back to front, top window gets priority */
	for (i = gui_window_count - 1; i >= 0; i--)
	{
		struct gui_window *w = &gui_windows[i];
		if (!w->visible || w->minimized) continue;
		if (px >= w->x && px < w->x + w->w && py >= w->y && py < w->y + w->h)
			return i;
	}
	return -1;
}

/* Check if click is on close button */
static int gui_hit_close(int widx, int px, int py)
{
	struct gui_window *w;
	int cbx, cby;
	if (widx < 0 || widx >= gui_window_count) return 0;
	w = &gui_windows[widx];
	cbx = w->x + w->w - GUI_BORDER_W - 20;
	cby = w->y + GUI_BORDER_W + 2;
	return (px >= cbx && px < cbx + 18 && py >= cby && py < cby + 18);
}

/* Check if click is on minimize button */
static int gui_hit_minimize(int widx, int px, int py)
{
	struct gui_window *w;
	int bx, by;
	if (widx < 0 || widx >= gui_window_count) return 0;
	w = &gui_windows[widx];
	bx = w->x + w->w - GUI_BORDER_W - 40;
	by = w->y + GUI_BORDER_W + 2;
	return (px >= bx && px < bx + 18 && py >= by && py < by + 18);
}

/* Check if click is on title bar (for dragging) */
static int gui_hit_titlebar(int widx, int px, int py)
{
	struct gui_window *w;
	if (widx < 0 || widx >= gui_window_count) return 0;
	w = &gui_windows[widx];
	return (px >= w->x + GUI_BORDER_W && px < w->x + w->w - GUI_BORDER_W - 40 &&
	        py >= w->y + GUI_BORDER_W && py < w->y + GUI_BORDER_W + GUI_TITLEBAR_H);
}

/* Check if click is on resize grip (bottom-right corner) */
static int gui_hit_resize(int widx, int px, int py)
{
	struct gui_window *w;
	if (widx < 0 || widx >= gui_window_count) return 0;
	w = &gui_windows[widx];
	return (px >= w->x + w->w - GUI_RESIZE_HANDLE &&
	        px < w->x + w->w &&
	        py >= w->y + w->h - GUI_RESIZE_HANDLE &&
	        py < w->y + w->h);
}

static void gui_close_window(int widx)
{
	int i;
	if (widx < 0 || widx >= gui_window_count) return;
	/* shift windows down */
	for (i = widx; i < gui_window_count - 1; i++)
		gui_windows[i] = gui_windows[i + 1];
	gui_window_count--;
	gui_drag_window = -1;
	gui_resize_window = -1;
	gui_focus_top();
}

/* The main GUI event loop — runs until user exits GUI mode */
static void gui_event_loop(void)
{
	unsigned int sw = screen_fb_width();
	unsigned int sh = screen_fb_height();
	unsigned long last_clock_tick = 0;
	int need_redraw = 1;
	int redraw_from = -1; /* redraw only windows from this index up */
	int frame_open = 0;

	/* Initial mouse position: center of screen */
	gui_mouse_x = (int)sw / 2;
	gui_mouse_y = (int)sh / 2;
	/* Store current driver accumulators as baseline for delta tracking */
	gui_mouse_prev_x = mouse_get_x();
	gui_mouse_prev_y = mouse_get_y();
	gui_mouse_buttons = 0;
	gui_mouse_prev_buttons = 0;
	gui_cursor_saved = 0;

	/* Disable preemptive scheduling — the GUI loop owns the CPU */
	task_set_preemption(0);

	/* Guarantee interrupts are enabled (required for hlt and IRQs) */
	__asm__ volatile("sti");

	/* Drain any leftover scancodes (e.g. Enter-release from typing 'gui') */
	while (scancode_queue_tail != scancode_queue_head)
		scancode_queue_tail = (scancode_queue_tail + 1) % SCANCODE_QUEUE_SIZE;

	screen_fb_begin_frame();
	gui_redraw_all();
	screen_fb_end_frame();

	for (;;)
	{
		int mx, my, mb;
		int dirty = 0;

		/* Everything drawn during one pass of the loop reaches the screen
		   in a single copy at the end of the pass: no flashing. */
		if (frame_open) screen_fb_end_frame();
		screen_fb_begin_frame();
		frame_open = 1;

		/* A command such as 'display' can change the size of the screen */
		if (sw != screen_fb_width() || sh != screen_fb_height())
		{
			int wi;
			sw = screen_fb_width();
			sh = screen_fb_height();
			for (wi = 0; wi < gui_window_count; wi++) gui_keep_on_desktop(&gui_windows[wi]);
			gui_cursor_saved = 0;
			need_redraw = 1;
		}

		/* Poll mouse */
		{
			/* Try USB first (QEMU/Proxmox sends movement via USB tablet) */
			usb_hid_poll();
			if (usb_mouse_valid())
			{
				if (usb_mouse_is_absolute())
				{
					/* Tablet: map 0-32767 to screen pixels */
					mx = (int)((unsigned long)usb_mouse_abs_x() * sw / 32768);
					my = (int)((unsigned long)usb_mouse_abs_y() * sh / 32768);
				}
				else
				{
					/* Relative USB mouse */
					mx = gui_mouse_x + usb_mouse_rel_dx();
					my = gui_mouse_y + usb_mouse_rel_dy();
				}
				mb = usb_mouse_buttons();
			}
			else
			{
				/* Fallback: PS/2 mouse */
				int raw_x = mouse_get_x();
				int raw_y = mouse_get_y();
				mx = gui_mouse_x + (raw_x - gui_mouse_prev_x);
				my = gui_mouse_y + (raw_y - gui_mouse_prev_y);
				gui_mouse_prev_x = raw_x;
				gui_mouse_prev_y = raw_y;
				mb = mouse_get_buttons();
			}
		}

		/* Clamp to screen */
		if (mx < 0) mx = 0;
		if (my < 0) my = 0;
		if (mx >= (int)sw) mx = (int)sw - 1;
		if (my >= (int)sh) my = (int)sh - 1;

		/* Mouse moved? */
		if (mx != gui_mouse_x || my != gui_mouse_y)
		{
			/* Erase old cursor */
			gui_restore_under_cursor(gui_mouse_x, gui_mouse_y);

			/* Handle dragging */
			if (gui_drag_window >= 0 && gui_drag_window < gui_window_count)
			{
				struct gui_window *dw = &gui_windows[gui_drag_window];
				dw->x = mx - gui_drag_ox;
				dw->y = my - gui_drag_oy;
				gui_keep_on_desktop(dw);
				dirty = 1;
			}

			/* Handle resize dragging */
			if (gui_resize_window >= 0 && gui_resize_window < gui_window_count)
			{
				struct gui_window *rw = &gui_windows[gui_resize_window];
				int nw = gui_resize_start_w + (mx - gui_resize_start_mx);
				int nh = gui_resize_start_h + (my - gui_resize_start_my);
				if (nw < GUI_MIN_WIN_W) nw = GUI_MIN_WIN_W;
				if (nh < GUI_MIN_WIN_H) nh = GUI_MIN_WIN_H;
				if (rw->x + nw > (int)sw) nw = (int)sw - rw->x;
				if (rw->y + nh > (int)sh - GUI_TASKBAR_H) nh = (int)sh - GUI_TASKBAR_H - rw->y;
				rw->w = nw;
				rw->h = nh;
				dirty = 1;
			}

			gui_mouse_x = mx;
			gui_mouse_y = my;

			if (dirty)
				gui_redraw_all();
			else
			{
				/* Keep the Start menu hover highlight following the mouse */
				if (gui_start_menu_open)
					gui_draw_start_menu();
				gui_draw_cursor(gui_mouse_x, gui_mouse_y);
			}
		}

		/* Mouse button events */
		if (mb != gui_mouse_prev_buttons)
		{
			int left_down = (mb & 1) && !(gui_mouse_prev_buttons & 1);
			int left_up = !(mb & 1) && (gui_mouse_prev_buttons & 1);

			if (left_down)
			{
				/* Check start menu first */
				if (gui_start_menu_open)
				{
					/* Check theme submenu first */
					int thi = gui_theme_menu_hit(mx, my);
					if (thi >= 0)
					{
						gui_current_theme = thi;
						/* Persist theme selection */
						gui_save_theme_index(thi);
						gui_start_menu_open = 0;
						gui_theme_menu_open = 0;
						need_redraw = 1;
					}
					else
					{
					int mi = gui_start_menu_hit(mx, my);
					if (mi == 5) /* Theme — toggle submenu, keep start menu open */
					{
						gui_theme_menu_open = !gui_theme_menu_open;
						need_redraw = 1;
					}
					else
					{
					gui_start_menu_open = 0;
					gui_theme_menu_open = 0;
					if (mi == 0) /* Terminal */
					{
						int widx = gui_create_terminal_window();
						if (widx >= 0) {
							gui_win_write_line(widx, "TG11-OS Terminal");
							gui_win_write(widx, "> ");
						}
					}
					else if (mi == 1) /* Paint */
					{
						gui_create_paint_window();
					}
					else if (mi == 2) /* Editor */
					{
						int widx = gui_create_editor_window();
						if (widx >= 0) {
							gui_win_write_line(widx, "TG11-OS Editor  --  Type to edit. Esc closes.");
						}
					}
					else if (mi == 3) /* Files */
					{
						gui_create_explorer_window();
					}
					else if (mi == 4) /* Hex Edit */
					{
						gui_create_hexedit_window();
					}
					else if (mi == 7) /* Exit GUI */
					{
						gui_active = 0;
						gui_mouse_prev_buttons = mb;
						screen_fb_end_frame();
						return;
					}
					/* If click was outside menu or on separator, just close menu */
					need_redraw = 1;
					}
				}
				} /* end else (theme submenu miss) */
				else if (gui_hit_start_button(mx, my))
				{
					gui_start_menu_open = !gui_start_menu_open;
					gui_theme_menu_open = 0;
					need_redraw = 1;
				}
				else
				{
					/* Close start menu if clicking elsewhere */
					if (gui_start_menu_open) { gui_start_menu_open = 0; gui_theme_menu_open = 0; need_redraw = 1; }

					int hit = gui_hit_test(mx, my);
					int bar = gui_taskbar_hit(mx, my);
					if (bar >= 0)
					{
						/* Taskbar: show the window, or put away the active one */
						if (bar == gui_focused)
						{
							gui_windows[bar].minimized = 1;
							gui_focus_top();
						}
						else
							gui_raise_window(bar);
						need_redraw = 1;
					}
					else if (hit >= 0)
					{
						hit = gui_raise_window(hit);
						if (gui_hit_minimize(hit, mx, my))
						{
							gui_windows[hit].minimized = 1;
							gui_focus_top();
							need_redraw = 1;
						}
						else if (gui_hit_close(hit, mx, my))
						{
							gui_close_window(hit);
							/* Don't exit GUI when closing windows — use Start > Exit */
							need_redraw = 1;
						}
						else if (gui_hit_resize(hit, mx, my))
						{
							gui_focused = hit;
							gui_resize_window = hit;
							gui_resize_start_w = gui_windows[hit].w;
							gui_resize_start_h = gui_windows[hit].h;
							gui_resize_start_mx = mx;
							gui_resize_start_my = my;
							need_redraw = 1;
						}
						else if (gui_hit_titlebar(hit, mx, my))
						{
							gui_focused = hit;
							gui_drag_window = hit;
							gui_drag_ox = mx - gui_windows[hit].x;
							gui_drag_oy = my - gui_windows[hit].y;
							need_redraw = 1;
						}
						else
						{
							gui_focused = hit;

							/* Paint: check toolbar/palette click or start drawing */
							if (gui_windows[hit].wtype == GUI_WTYPE_PAINT)
							{
								struct gui_window *pw = &gui_windows[hit];
								int cx2 = pw->x + GUI_BORDER_W;
								int cy2 = pw->y + GUI_BORDER_W + GUI_TITLEBAR_H;
								int toolbar_y2 = cy2;
								int canvas_y2 = cy2 + GUI_PAINT_TOOLBAR_H;
								int canvas_h = pw->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H - GUI_PAINT_PALETTE_H - GUI_PAINT_TOOLBAR_H;
								int palette_y = canvas_y2 + canvas_h;
								int cw2 = pw->w - GUI_BORDER_W * 2;

								if (my >= toolbar_y2 && my < toolbar_y2 + GUI_PAINT_TOOLBAR_H)
								{
									/* Clicked on toolbar — pick tool or change brush size */
									int btn_w = 50;
									int ti = (mx - cx2 - 4) / (btn_w + 4);
									if (ti >= 0 && ti < GUI_PAINT_TOOL_COUNT &&
									    mx >= cx2 + 4 + ti * (btn_w + 4) &&
									    mx < cx2 + 4 + ti * (btn_w + 4) + btn_w)
									{
										pw->paint_tool = ti;
									}
									else
									{
										/* Click in brush size area — cycle: 1,2,3,5 */
										int ns = pw->paint_brush_size + 1;
										if (ns == 4) ns = 5;
										if (ns > 5) ns = 1;
										pw->paint_brush_size = ns;
									}
									need_redraw = 1;
								}
								else if (my >= palette_y && my < palette_y + GUI_PAINT_PALETTE_H)
								{
									/* Clicked on palette — pick color */
									int swatch_w = cw2 / GUI_PAINT_COLORS;
									if (swatch_w < 8) swatch_w = 8;
									int pi = (mx - cx2) / swatch_w;
									if (pi >= 0 && pi < GUI_PAINT_COLORS)
										pw->paint_color = gui_paint_palette[pi];
									need_redraw = 1;
								}
								else if (mx >= cx2 && mx < cx2 + cw2 &&
								         my >= canvas_y2 && my < canvas_y2 + canvas_h)
								{
									/* Start drawing on canvas */
									int bpx = mx - cx2;
									int bpy = my - canvas_y2;
									gui_paint_set_clip(cw2, canvas_h);
									pw->paint_drawing = 1;
									pw->paint_line_x0 = bpx;
									pw->paint_line_y0 = bpy;
									pw->paint_line_x1 = bpx;
									pw->paint_line_y1 = bpy;
									if (pw->paint_tool == GUI_PAINT_TOOL_BRUSH ||
									    pw->paint_tool == GUI_PAINT_TOOL_ERASER)
									{
										unsigned int dc = (pw->paint_tool == GUI_PAINT_TOOL_ERASER) ? 0xFFFFFF : pw->paint_color;
										gui_paint_brush_circle(bpx, bpy, pw->paint_brush_size, dc);
										need_redraw = 1;
									}
									else if (pw->paint_tool == GUI_PAINT_TOOL_FILL)
									{
										gui_paint_buf_flood(bpx, bpy, pw->paint_color);
										pw->paint_drawing = 0;
										need_redraw = 1;
									}
								}
							}
							/* Explorer: click to select, double-click to open */
							else if (gui_windows[hit].wtype == GUI_WTYPE_EXPLORER)
							{
								struct gui_window *ew = &gui_windows[hit];
								unsigned int ew_fh = screen_fb_cell_h();
								int bar_h = (int)ew_fh + 4;
								int list_y = ew->y + GUI_BORDER_W + GUI_TITLEBAR_H + bar_h;
								int list_h = ew->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H - bar_h;
								int visible_rows = list_h / GUI_EXPLORER_ITEM_H;
								int has_parent = (ew->filepath[0] != '\0' &&
								                  !(ew->filepath[0] == '/' && ew->filepath[1] == '\0'));
								(void)visible_rows;

								if (my >= list_y && my < list_y + list_h)
								{
									int row_clicked = (my - list_y) / GUI_EXPLORER_ITEM_H;
									int old_selected = ew->explorer_selected;

									if (has_parent && ew->explorer_scroll == 0)
									{
										if (row_clicked == 0)
										{
											/* Clicked ".." — go up */
											if (old_selected == -1)
												gui_explorer_go_up(ew);
											else
												ew->explorer_selected = -1;
											need_redraw = 1;
										}
										else
										{
											int entry_idx = ew->explorer_scroll + row_clicked - 1;
											if (entry_idx >= 0 && entry_idx < ew->explorer_count)
											{
												if (old_selected == entry_idx)
													gui_explorer_open_selected(ew);
												else
													ew->explorer_selected = entry_idx;
											}
										}
									}
									else
									{
										int entry_idx = ew->explorer_scroll + row_clicked;
										if (entry_idx >= 0 && entry_idx < ew->explorer_count)
										{
											if (old_selected == entry_idx)
												gui_explorer_open_selected(ew);
											else
												ew->explorer_selected = entry_idx;
										}
									}
									need_redraw = 1;
								}
							}
							need_redraw = 1;
						}
					}
				}
			}
			if (left_up)
			{
				gui_drag_window = -1;
				gui_resize_window = -1;
				/* Stop paint drawing — commit line/rect on release */
				if (gui_focused >= 0 && gui_focused < gui_window_count &&
				    gui_windows[gui_focused].wtype == GUI_WTYPE_PAINT &&
				    gui_windows[gui_focused].paint_drawing)
				{
					struct gui_window *pw2 = &gui_windows[gui_focused];
					int cx3 = pw2->x + GUI_BORDER_W;
					int canvas_y3 = pw2->y + GUI_BORDER_W + GUI_TITLEBAR_H + GUI_PAINT_TOOLBAR_H;
					int bpx2 = mx - cx3;
					int bpy2 = my - canvas_y3;
					gui_paint_set_clip(pw2->w - GUI_BORDER_W * 2,
						pw2->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H - GUI_PAINT_PALETTE_H - GUI_PAINT_TOOLBAR_H);
					if (pw2->paint_tool == GUI_PAINT_TOOL_LINE)
					{
						gui_paint_buf_line(pw2->paint_line_x0, pw2->paint_line_y0,
							bpx2, bpy2, pw2->paint_brush_size, pw2->paint_color);
						need_redraw = 1;
					}
					else if (pw2->paint_tool == GUI_PAINT_TOOL_RECT)
					{
						gui_paint_buf_rect(pw2->paint_line_x0, pw2->paint_line_y0,
							bpx2, bpy2, pw2->paint_brush_size, pw2->paint_color);
						need_redraw = 1;
					}
					pw2->paint_drawing = 0;
					need_redraw = 1; /* drop any preview */
				}
			}
			gui_mouse_prev_buttons = mb;
		}

		/* Paint: continuous drawing while mouse held */
		if ((mb & 1) && gui_focused >= 0 && gui_focused < gui_window_count &&
		    gui_windows[gui_focused].wtype == GUI_WTYPE_PAINT &&
		    gui_windows[gui_focused].paint_drawing)
		{
			struct gui_window *pw = &gui_windows[gui_focused];
			int cx2 = pw->x + GUI_BORDER_W;
			int canvas_y2 = pw->y + GUI_BORDER_W + GUI_TITLEBAR_H + GUI_PAINT_TOOLBAR_H;
			int canvas_h = pw->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H - GUI_PAINT_PALETTE_H - GUI_PAINT_TOOLBAR_H;
			int cw2 = pw->w - GUI_BORDER_W * 2;

			{
				int bpx = mx - cx2;
				int bpy = my - canvas_y2;
				gui_paint_set_clip(cw2, canvas_h);
				if (pw->paint_tool == GUI_PAINT_TOOL_BRUSH ||
				    pw->paint_tool == GUI_PAINT_TOOL_ERASER)
				{
					if (bpx != pw->paint_line_x0 || bpy != pw->paint_line_y0)
					{
						unsigned int dc = (pw->paint_tool == GUI_PAINT_TOOL_ERASER) ? 0xFFFFFF : pw->paint_color;
						/* Line from the last point to this one (clipped to the
						   canvas), so strokes stay joined even when the mouse
						   leaves the canvas and comes back. */
						gui_paint_buf_line(pw->paint_line_x0, pw->paint_line_y0,
							bpx, bpy, pw->paint_brush_size, dc);
						pw->paint_line_x0 = bpx;
						pw->paint_line_y0 = bpy;
						if (redraw_from < 0 || redraw_from > gui_focused) redraw_from = gui_focused;
					}
				}
				else if (bpx != pw->paint_line_x1 || bpy != pw->paint_line_y1)
				{
					/* Line/rect: track the end point and show a preview */
					pw->paint_line_x1 = bpx;
					pw->paint_line_y1 = bpy;
					if (redraw_from < 0 || redraw_from > gui_focused) redraw_from = gui_focused;
				}
			}
		}

		/* Poll keyboard — process all queued scancodes this frame */
		while (scancode_queue_tail != scancode_queue_head)
		{
			unsigned char sc = scancode_queue[scancode_queue_tail];
			int is_extended = gui_key_extended;
			scancode_queue_tail = (scancode_queue_tail + 1) % SCANCODE_QUEUE_SIZE;
			gui_key_extended = (sc == 0xE0);

			/* Some keyboards wrap arrow keys in Shift codes that nobody pressed */
			if (is_extended && ((sc & 0x7F) == 0x2A || (sc & 0x7F) == 0x36)) continue;

			/* Modifier tracking */
			if (sc == 0x2A || sc == 0x36) { shift_held = 1; continue; }
			if (sc == 0xAA || sc == 0xB6) { shift_held = 0; continue; }
			if (sc == 0x1D) { ctrl_held = 1; continue; }
			if (sc == 0x9D) { ctrl_held = 0; continue; }
			if (sc == 0x38) { alt_held = 1; continue; }
			if (sc == 0xB8) { alt_held = 0; continue; }
			if (sc >= 0x80) continue; /* key release */

			/* Esc: close start menu, or close focused editor/paint, or (if no windows) do nothing */
			if (sc == 0x01)
			{
				if (gui_start_menu_open) { gui_start_menu_open = 0; need_redraw = 1; continue; }
				/* If focused window is paint or editor, close it */
				if (gui_focused >= 0 && gui_focused < gui_window_count &&
				    gui_windows[gui_focused].wtype != GUI_WTYPE_TERMINAL)
				{
					gui_close_window(gui_focused);
					need_redraw = 1;
					continue;
				}
				/* Don't exit GUI on Esc — use Start > Exit GUI */
				continue;
			}

			/* Arrow key mouse movement removed — arrows are handled by
			   individual window types (editor, hexedit, explorer, terminal) */

			/* Tab simulates a left click at the current cursor position */
			if (sc == 0x0F) /* Tab */
			{
				int hit = gui_hit_test(gui_mouse_x, gui_mouse_y);
				if (hit >= 0)
				{
					if (gui_hit_close(hit, gui_mouse_x, gui_mouse_y))
					{
						gui_close_window(hit);
					}
					else
						gui_raise_window(hit);
					need_redraw = 1;
				}
				continue;
			}

			/* ── Type into focused window (dispatch by type) ──── */
			if (gui_focused >= 0 && gui_focused < gui_window_count)
			{
				struct gui_window *fwin = &gui_windows[gui_focused];

				/* ── EDITOR window keyboard handling ── */
				if (fwin->wtype == GUI_WTYPE_EDITOR)
				{
					char c = translate_scancode(sc);

					/* Ctrl+S: save file */
					if (ctrl_held && sc == 0x1F && fwin->filepath[0] != '\0')
					{
						/* Flatten text grid into a linear buffer */
						static char save_buf[GUI_WIN_TEXT_COLS * GUI_WIN_TEXT_ROWS + GUI_WIN_TEXT_ROWS];
						int save_len = 0;
						int sr, sc2;
						for (sr = 0; sr < fwin->text_rows - 1; sr++)
						{
							int line_end = fwin->text_cols - 1;
							while (line_end >= 0 && fwin->text[sr * fwin->text_cols + line_end] == ' ')
								line_end--;
							for (sc2 = 0; sc2 <= line_end; sc2++)
								save_buf[save_len++] = fwin->text[sr * fwin->text_cols + sc2];
							/* Always add newline unless this is a completely empty trailing line */
							if (line_end >= 0 || sr == 0)
								save_buf[save_len++] = '\n';
							else
							{
								/* Check if any subsequent rows have content */
								int has_more = 0, cr;
								for (cr = sr + 1; cr < fwin->text_rows - 1; cr++)
								{
									int ce;
									for (ce = 0; ce < fwin->text_cols; ce++)
										if (fwin->text[cr * fwin->text_cols + ce] != ' ') { has_more = 1; break; }
									if (has_more) break;
								}
								if (has_more)
									save_buf[save_len++] = '\n';
								else
									break; /* stop at trailing blank lines */
							}
						}
						/* Write file */
						if (fat_mode_active())
						{
							char resolved[128];
							if (fat_resolve_path(fwin->filepath, resolved, sizeof(resolved)) == 0)
								fat32_write_file_path(resolved, (const unsigned char *)save_buf, save_len);
						}
						else
						{
							fs_write_file(fwin->filepath, (const unsigned char *)save_buf, save_len);
						}
						fwin->editor_modified = 0;
						need_redraw = 1;
						continue;
					}

					/* Arrow keys move cursor in editor */
					if (sc == 0x48) /* Up */
					{
						if (fwin->text_row > 0) fwin->text_row--;
						need_redraw = 1; continue;
					}
					if (sc == 0x50) /* Down */
					{
						if (fwin->text_row < fwin->text_rows - 2) fwin->text_row++; /* -2: status bar */
						need_redraw = 1; continue;
					}
					if (sc == 0x4B) /* Left */
					{
						if (fwin->text_col > 0) fwin->text_col--;
						else if (fwin->text_row > 0) { fwin->text_row--; fwin->text_col = fwin->text_cols - 1; }
						need_redraw = 1; continue;
					}
					if (sc == 0x4D) /* Right */
					{
						if (fwin->text_col < fwin->text_cols - 1) fwin->text_col++;
						else if (fwin->text_row < fwin->text_rows - 2) { fwin->text_row++; fwin->text_col = 0; }
						need_redraw = 1; continue;
					}
					if (sc == 0x47) /* Home */
					{
						fwin->text_col = 0; need_redraw = 1; continue;
					}
					if (sc == 0x4F) /* End */
					{
						/* Find end of text on current line */
						int ei = fwin->text_cols - 1;
						while (ei > 0 && fwin->text[fwin->text_row * fwin->text_cols + ei] == ' ') ei--;
						fwin->text_col = ei + 1;
						if (fwin->text_col >= fwin->text_cols) fwin->text_col = fwin->text_cols - 1;
						need_redraw = 1; continue;
					}

					if (sc == 0x1C) /* Enter */
					{
						if (fwin->text_row < fwin->text_rows - 2)
						{
							fwin->text_row++;
							fwin->text_col = 0;
						}
						fwin->editor_modified = 1;
						need_redraw = 1;
					}
					else if (sc == 0x0E) /* Backspace */
					{
						if (fwin->text_col > 0)
						{
							fwin->text_col--;
							fwin->text[fwin->text_row * fwin->text_cols + fwin->text_col] = ' ';
							fwin->editor_modified = 1;
							need_redraw = 1;
						}
						else if (fwin->text_row > 0)
						{
							fwin->text_row--;
							fwin->text_col = fwin->text_cols - 1;
							fwin->editor_modified = 1;
							need_redraw = 1;
						}
					}
					else if (sc == 0x53) /* Delete */
					{
						int off = fwin->text_row * fwin->text_cols + fwin->text_col;
						int ei;
						for (ei = off; ei < fwin->text_row * fwin->text_cols + fwin->text_cols - 1; ei++)
							fwin->text[ei] = fwin->text[ei + 1];
						fwin->text[fwin->text_row * fwin->text_cols + fwin->text_cols - 1] = ' ';
						fwin->editor_modified = 1;
						need_redraw = 1;
					}
					else if (c != '\0')
					{
						int off = fwin->text_row * fwin->text_cols + fwin->text_col;
						fwin->text[off] = c;
						fwin->text_col++;
						if (fwin->text_col >= fwin->text_cols)
						{
							fwin->text_col = 0;
							if (fwin->text_row < fwin->text_rows - 2) fwin->text_row++;
						}
						fwin->editor_modified = 1;
						need_redraw = 1;
					}
					continue; /* editor consumed the key */
				}

				/* ── PAINT window: ignore keyboard (except handled above) ── */
				if (fwin->wtype == GUI_WTYPE_PAINT)
					continue;

				/* ── HEXEDIT window keyboard handling ── */
				if (fwin->wtype == GUI_WTYPE_HEXEDIT)
				{
					unsigned int hex_fh = screen_fb_cell_h();
					int hex_ch = fwin->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H;
					int hex_vis = hex_ch / (int)hex_fh - 1; /* minus status bar */
					int hex_bytes_per_page = hex_vis * 16;
					if (hex_vis < 1) hex_vis = 1;

					/* Ctrl+S: save hex data */
					if (ctrl_held && sc == 0x1F && fwin->filepath[0] != '\0')
					{
						if (fat_mode_active())
						{
							char resolved[128];
							if (fat_resolve_path(fwin->filepath, resolved, sizeof(resolved)) == 0)
								fat32_write_file_path(resolved, fwin->hex_data, fwin->hex_size);
						}
						else
						{
							fs_write_file(fwin->filepath, fwin->hex_data, fwin->hex_size);
						}
						fwin->editor_modified = 0;
						need_redraw = 1;
						continue;
					}

					/* Arrow keys */
					if (sc == 0x4D) /* Right */
					{
						if (fwin->hex_nibble == 0)
							fwin->hex_nibble = 1;
						else
						{
							fwin->hex_nibble = 0;
							if (fwin->hex_cursor + 1 < fwin->hex_size)
								fwin->hex_cursor++;
						}
						need_redraw = 1; continue;
					}
					if (sc == 0x4B) /* Left */
					{
						if (fwin->hex_nibble == 1)
							fwin->hex_nibble = 0;
						else
						{
							fwin->hex_nibble = 1;
							if (fwin->hex_cursor > 0)
								fwin->hex_cursor--;
						}
						need_redraw = 1; continue;
					}
					if (sc == 0x50) /* Down */
					{
						if (fwin->hex_cursor + 16 < fwin->hex_size)
							fwin->hex_cursor += 16;
						need_redraw = 1; continue;
					}
					if (sc == 0x48) /* Up */
					{
						if (fwin->hex_cursor >= 16)
							fwin->hex_cursor -= 16;
						need_redraw = 1; continue;
					}
					if (sc == 0x49) /* PgUp */
					{
						if (fwin->hex_cursor >= (unsigned long)hex_bytes_per_page)
							fwin->hex_cursor -= (unsigned long)hex_bytes_per_page;
						else
							fwin->hex_cursor = 0;
						need_redraw = 1; continue;
					}
					if (sc == 0x51) /* PgDn */
					{
						fwin->hex_cursor += (unsigned long)hex_bytes_per_page;
						if (fwin->hex_cursor >= fwin->hex_size && fwin->hex_size > 0)
							fwin->hex_cursor = fwin->hex_size - 1;
						need_redraw = 1; continue;
					}
					if (sc == 0x47) /* Home */
					{
						fwin->hex_cursor = 0;
						fwin->hex_nibble = 0;
						need_redraw = 1; continue;
					}
					if (sc == 0x4F) /* End */
					{
						if (fwin->hex_size > 0) fwin->hex_cursor = fwin->hex_size - 1;
						fwin->hex_nibble = 0;
						need_redraw = 1; continue;
					}

					/* Hex digit input: 0-9, A-F */
					{
						int hval = -1;
						char c2 = translate_scancode(sc);
						if (c2 >= '0' && c2 <= '9') hval = c2 - '0';
						else if (c2 >= 'a' && c2 <= 'f') hval = c2 - 'a' + 10;
						else if (c2 >= 'A' && c2 <= 'F') hval = c2 - 'A' + 10;

						if (hval >= 0 && fwin->hex_cursor < fwin->hex_size)
						{
							unsigned char b = fwin->hex_data[fwin->hex_cursor];
							if (fwin->hex_nibble == 0)
								b = (unsigned char)((hval << 4) | (b & 0x0F));
							else
								b = (unsigned char)((b & 0xF0) | hval);
							fwin->hex_data[fwin->hex_cursor] = b;
							fwin->editor_modified = 1;
							/* Advance to next nibble/byte */
							if (fwin->hex_nibble == 0)
								fwin->hex_nibble = 1;
							else
							{
								fwin->hex_nibble = 0;
								if (fwin->hex_cursor + 1 < fwin->hex_size)
									fwin->hex_cursor++;
							}
							need_redraw = 1;
						}
					}

					/* Auto-scroll hex view to keep cursor visible */
					{
						unsigned long cursor_row = fwin->hex_cursor / 16;
						unsigned long offset_row = fwin->hex_offset / 16;
						if (cursor_row < offset_row)
							fwin->hex_offset = cursor_row * 16;
						else if (cursor_row >= offset_row + (unsigned long)hex_vis)
							fwin->hex_offset = (cursor_row - (unsigned long)hex_vis + 1) * 16;
					}
					continue;
				}

				/* ── EXPLORER window keyboard handling ── */
				if (fwin->wtype == GUI_WTYPE_EXPLORER)
				{
					if (sc == 0x48) /* Up */
					{
						if (fwin->explorer_selected > 0)
							fwin->explorer_selected--;
						else
							fwin->explorer_selected = -1; /* select ".." */
						/* Scroll if needed */
						if (fwin->explorer_selected == -1)
							fwin->explorer_scroll = 0;
						else if (fwin->explorer_selected < fwin->explorer_scroll)
							fwin->explorer_scroll = fwin->explorer_selected;
						need_redraw = 1;
					}
					else if (sc == 0x50) /* Down */
					{
						if (fwin->explorer_selected < fwin->explorer_count - 1)
							fwin->explorer_selected++;
						{
							unsigned int ew_fh = screen_fb_cell_h();
							int bar_h = (int)ew_fh + 4;
							int list_h = fwin->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H - bar_h;
							int vis = list_h / GUI_EXPLORER_ITEM_H;
							int has_par = (fwin->filepath[0] != '\0' &&
							               !(fwin->filepath[0] == '/' && fwin->filepath[1] == '\0'));
							if (has_par) vis--;
							if (fwin->explorer_selected >= fwin->explorer_scroll + vis)
								fwin->explorer_scroll = fwin->explorer_selected - vis + 1;
						}
						need_redraw = 1;
					}
					else if (sc == 0x49) /* Page Up */
					{
						unsigned int ew_fh = screen_fb_cell_h();
						int bar_h = (int)ew_fh + 4;
						int list_h = fwin->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H - bar_h;
						int vis = list_h / GUI_EXPLORER_ITEM_H;
						int has_par = (fwin->filepath[0] != '\0' &&
						               !(fwin->filepath[0] == '/' && fwin->filepath[1] == '\0'));
						if (has_par) vis--;
						fwin->explorer_selected -= vis;
						if (fwin->explorer_selected < 0)
							fwin->explorer_selected = has_par ? -1 : 0;
						if (fwin->explorer_selected == -1)
							fwin->explorer_scroll = 0;
						else if (fwin->explorer_selected < fwin->explorer_scroll)
							fwin->explorer_scroll = fwin->explorer_selected;
						need_redraw = 1;
					}
					else if (sc == 0x51) /* Page Down */
					{
						unsigned int ew_fh = screen_fb_cell_h();
						int bar_h = (int)ew_fh + 4;
						int list_h = fwin->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H - bar_h;
						int vis = list_h / GUI_EXPLORER_ITEM_H;
						int has_par = (fwin->filepath[0] != '\0' &&
						               !(fwin->filepath[0] == '/' && fwin->filepath[1] == '\0'));
						if (has_par) vis--;
						fwin->explorer_selected += vis;
						if (fwin->explorer_selected >= fwin->explorer_count)
							fwin->explorer_selected = fwin->explorer_count - 1;
						if (fwin->explorer_selected >= fwin->explorer_scroll + vis)
							fwin->explorer_scroll = fwin->explorer_selected - vis + 1;
						need_redraw = 1;
					}
					else if (sc == 0x47) /* Home */
					{
						int has_par = (fwin->filepath[0] != '\0' &&
						               !(fwin->filepath[0] == '/' && fwin->filepath[1] == '\0'));
						fwin->explorer_selected = has_par ? -1 : 0;
						fwin->explorer_scroll = 0;
						need_redraw = 1;
					}
					else if (sc == 0x4F) /* End */
					{
						unsigned int ew_fh = screen_fb_cell_h();
						int bar_h = (int)ew_fh + 4;
						int list_h = fwin->h - GUI_BORDER_W * 2 - GUI_TITLEBAR_H - bar_h;
						int vis = list_h / GUI_EXPLORER_ITEM_H;
						int has_par = (fwin->filepath[0] != '\0' &&
						               !(fwin->filepath[0] == '/' && fwin->filepath[1] == '\0'));
						if (has_par) vis--;
						fwin->explorer_selected = fwin->explorer_count - 1;
						if (fwin->explorer_selected >= fwin->explorer_scroll + vis)
							fwin->explorer_scroll = fwin->explorer_selected - vis + 1;
						need_redraw = 1;
					}
					else if (sc == 0x1C) /* Enter */
					{
						if (fwin->explorer_selected == -1)
							gui_explorer_go_up(fwin);
						else
							gui_explorer_open_selected(fwin);
						need_redraw = 1;
					}
					else if (sc == 0x0E) /* Backspace — go up */
					{
						gui_explorer_go_up(fwin);
						need_redraw = 1;
					}
					continue;
				}

				/* ── TERMINAL window keyboard handling (original) ── */
				{
					if (sc == 0x1C) /* Enter */
					{
						/* The next prompt goes below the whole line */
						fwin->line_pos = fwin->line_len;
						if (fwin->line_start >= 0) gui_line_draw(fwin, fwin->line_len);
						gui_win_putc(gui_focused, '\n');
						{
							char cmd[128];
							int ci = 0, ti = 0;
							while (fwin->line[ti] == ' ') ti++;
							while (fwin->line[ti] && ci < 126) cmd[ci++] = fwin->line[ti++];
							cmd[ci] = '\0';
							while (ci > 0 && cmd[ci - 1] == ' ') cmd[--ci] = '\0';
							gui_line_reset(fwin);
							if (ci > 0) terminal_history_add(cmd);

							if (string_equals(cmd, "exit") || string_equals(cmd, "quit"))
							{
								gui_close_window(gui_focused);
								need_redraw = 1;
								continue; /* no prompt into the next window */
							}
							else if (string_equals(cmd, "clear") || string_equals(cmd, "cls"))
							{
								int ci2;
								for (ci2 = 0; ci2 < fwin->text_cols * fwin->text_rows; ci2++)
								{
									fwin->text[ci2] = ' ';
									fwin->attrs[ci2] = terminal_text_color;
								}
								fwin->text_col = 0;
								fwin->text_row = 0;
								need_redraw = 1;
							}
							else if (string_starts_with(cmd, "guitheme ") || string_starts_with(cmd, "guitheme\t"))
							{
								/* Switch GUI desktop theme by name from terminal */
								const char *gtn = cmd + 9;
								int gti, found = 0;
								while (*gtn == ' ') gtn++;
								for (gti = 0; gti < GUI_THEME_COUNT; gti++)
								{
									if (gui_themes[gti].name && string_equals_ci(gui_themes[gti].name, gtn))
									{
										gui_current_theme = gti;
										/* Persist */
										gui_save_theme_index(gti);
										gui_win_write_line(gui_focused, "GUI theme changed.");
										found = 1;
										break;
									}
								}
								if (!found)
									gui_win_write_line(gui_focused, "GUI theme not found. Use Start > Theme menu.");
								need_redraw = 1;
							}
							else if (string_equals(cmd, "guithemes"))
							{
								int gti;
								gui_win_write_line(gui_focused, "GUI themes:");
								for (gti = 0; gti < GUI_THEME_COUNT; gti++)
								{
									if (gui_themes[gti].name)
									{
										gui_win_write(gui_focused, "  ");
										gui_win_write(gui_focused, gui_themes[gti].name);
										if (gti == gui_current_theme)
											gui_win_write(gui_focused, " (active)");
										gui_win_putc(gui_focused, '\n');
									}
								}
								need_redraw = 1;
							}
							else if (ci > 0)
							{
								unsigned long ki = 0;
								while (cmd[ki] && ki + 1 < INPUT_BUFFER_SIZE) { input_buffer[ki] = cmd[ki]; ki++; }
								input_buffer[ki] = '\0';
								input_length = ki;
								gui_run_command(gui_focused);
							}
						}
						if (gui_focused >= 0 && gui_focused < gui_window_count)
							gui_win_write(gui_focused, "> ");
						need_redraw = 1;
					}
					else
					{
						gui_line_key(fwin, sc, is_extended);
						need_redraw = 1;
					}
				}
			}
		}

		/* Update clock every ~100 ticks (1 second) */
		{
			unsigned long now = timer_ticks();
			if (now - last_clock_tick >= 100)
			{
				last_clock_tick = now;
				gui_restore_under_cursor(gui_mouse_x, gui_mouse_y);
				gui_draw_taskbar_clock();
				gui_draw_cursor(gui_mouse_x, gui_mouse_y);
			}
		}

		if (need_redraw)
		{
			gui_restore_under_cursor(gui_mouse_x, gui_mouse_y);
			gui_redraw_all();
			need_redraw = 0;
		}
		else if (redraw_from >= 0 && redraw_from < gui_window_count)
		{
			/* Only one window changed (e.g. a paint stroke): redraw it and
			   anything stacked above it, not the whole desktop. */
			int wi;
			gui_restore_under_cursor(gui_mouse_x, gui_mouse_y);
			for (wi = redraw_from; wi < gui_window_count; wi++)
				gui_draw_window(wi);
			if (gui_start_menu_open)
				gui_draw_start_menu();
			gui_draw_cursor(gui_mouse_x, gui_mouse_y);
		}
		redraw_from = -1;

		screen_fb_end_frame();
		frame_open = 0;

		/* Keep network stack alive */
		net_poll();

		/* Idle until next interrupt (keyboard, mouse, or timer at 100 Hz) */
		__asm__ volatile("sti; hlt");
	}
}

void cmd_gui(const char *args)
{
	(void)args;
	if (!screen_fb_is_active())
	{
		terminal_write_line("gui: framebuffer not active (run 'display fb' first)");
		return;
	}

	gui_active = 1;
	gui_window_count = 0;
	gui_focused = -1;
	gui_drag_window = -1;
	gui_resize_window = -1;
	gui_start_menu_open = 0;
	gui_theme_menu_open = 0;

	/* Load any saved custom themes */
	gui_load_custom_themes();

	/* Load persisted theme selection */
	{
		static unsigned char tdata[16];
		unsigned long tsize = 0;
		if (gui_cfg_read("/desktop/guitheme.cfg", tdata, sizeof(tdata) - 1, &tsize) == 0)
		{
			int ti = 0, i2;
			tdata[tsize] = 0;
			for (i2 = 0; tdata[i2] >= '0' && tdata[i2] <= '9'; i2++)
				ti = ti * 10 + (tdata[i2] - '0');
			if (ti >= 0 && ti < GUI_THEME_COUNT)
				gui_current_theme = ti;
		}
	}

	/* Create initial terminal window */
	{
		int widx = gui_create_terminal_window();
		if (widx >= 0)
		{
			gui_win_write_line(widx, "TG11-OS Desktop");
			gui_win_write_line(widx, "Type commands. 'exit' closes this window, Start > Exit GUI leaves.");
			gui_win_write(widx, "> ");
		}
	}

	/* The desktop owns the framebuffer now: text console output (from
	   commands like theme, clear or display) must not paint over it. */
	screen_fb_set_text_suppressed(1);

	gui_event_loop();

	/* Re-enable preemptive scheduling */
	task_set_preemption(1);

	/* Restore text mode display */
	screen_fb_set_text_suppressed(0);
	screen_clear();
	terminal_write_line("Returned to text mode.");
}

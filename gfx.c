#include "gfx.h"
#include "font.h"
#include "scores.h"

//static const char FONT_CHARS[] = "SNAKEHOBYRDCLVUGPXIT0123456789";

/*
 * The following are the primitives (32 bit pixels, Pitch is in pixels not bytes.)
 */

// Simple helper to draw a pixel on a linear framebuffer (32 bit RGB/BRG format)
void draw_pixel(BootInfo *info, UINT32 x, UINT32 y, UINT32 color) {
	if (x >= info->Width || y >= info->Height) return;
	
	volatile UINT32 *fb = ( volatile UINT32 *)info->FrameBufferBase;
	UINTN offset = (UINTN)y * info->Pitch + x;
	fb[offset] = color;
}

// Draw a filled square block
void draw_box(BootInfo *info, UINT32 start_x, UINT32 start_y, UINT32 size, UINT32 color){
	for (UINT32 y = 0; y < size; y++) {
		for (UINT32 x = 0; x < size; x++) {
			draw_pixel(info, start_x + x, start_y + y, color);
		}
	}
}

// Fill the screen with pixels of given color
void fill_screen(BootInfo *info, UINT32 color){
	volatile UINT32 *fb = (volatile UINT32 *)info->FrameBufferBase;
	UINTN total = (UINTN)info->Pitch * info->Height;

	for (UINTN i = 0; i < total; i++){
		fb[i] = color;
	}
}

// Text drawing shit. 

void draw_menu(BootInfo *bi, const char *const *items, UINT32 n, UINT32 selected, UINT32 y, UINT32 scale, UINT32 on, UINT32 off, UINT32 bg){
	const UINT32 row = 10 * scale;
	UINT32 maxlen = 0;
	for (UINT32 i = 0; i < n; i++){
		UINT32 len = 0;
		while (items[i][len])len++;
		if(len > maxlen) maxlen = len;
	}
	UINT32 w = maxlen * 6 * scale + 2 * scale;
	UINT32 x = (w < bi->Width) ? (bi->Width - w) / 2 : 0;

	fill_rect(bi, x, y, w, n*row, bg);
	for(UINT32 i = 0; i < n; i++){
		draw_text_centered(bi, items[i], y + i * row, scale, i == selected ? on : off);
	}
}

void draw_text(BootInfo *info, const char *t, UINT32 x, UINT32 y, UINT32 scale, UINT32 color){
	for(; *t; t++, x+= 6 * scale) draw_char(info, *t, x, y, scale, color);
}

void draw_number(BootInfo *info, UINT32 v, UINT32 x, UINT32 y, UINT32 scale, UINT32 color){
	char buf[11];
	int n = 0;
	if(v == 0) buf[n++] = '0';
	while (v > 0 && n < 10) {buf[n++] = (char)('0' + v % 10); v/=10; }
	for (int i = n - 1; i >= 0; i--, x += 6 * scale)
		draw_char(info, buf[i], x, y, scale, color);
}

void draw_char(BootInfo *info, char c, UINT32 x, UINT32 y, UINT32 scale, UINT32 color){
	if(c >= 'a' && c <= 'z') c = (char)(c - 32);
	const uint8_t *glyph = FONT[(uint8_t)c & 0x7F]; // index cannot leave the table
	for (UINT32 row = 0; row < 7; row++){
		for (UINT32 col = 0; col < 5; col++){
			if(glyph[row] & (0x10 >> col))
				draw_box(info, x + col * scale, y + row * scale, scale, color);
		}
	}
}


void draw_text_centered(BootInfo *info, const char *text, UINT32 y, UINT32 scale, UINT32 color){
	UINT32 n = 0;
	while (text[n]) n++;

	// each glyph is 5 columns plus 1 column of space 
	UINT32 width = n ? n * 6 * scale - scale : 0;
	UINT32 x = (width < info->Width) ? (info->Width - width)/2 : 0;

	for(UINT32 i = 0; i < n; i++, x += 6 * scale){
		draw_char(info, text[i], x, y, scale, color);
	}
}

void fill_rect(BootInfo *info, UINT32 x, UINT32 y, UINT32 w, UINT32 h, UINT32 color){
	for (UINT32 j = 0; j < h; j++)
		for (UINT32 i = 0; i < w; i++)
			draw_pixel(info, x+i, y+j, color);
}

void draw_scoreboard(BootInfo *bi, UINT32 y, UINT32 scale, UINT32 head, UINT32 text, UINT32 bg){
	const UINT32 cw = 6 * scale, row = 10 * scale;
	const UINT32 block_w = 16 * cw;
	UINT32 x0 = (block_w < bi->Width) ? (bi->Width - block_w)/ 2:0;

	fill_rect(bi, x0, y, block_w, 4 * row, bg);
	for (UINT32 i = 0; i < HS_COUNT; i++){
		const HighScore *h = scores_get(i);
		UINT32 ry = y + (i + 1) * row;
		draw_char(bi, (char)('1' + i), x0, ry, scale, head);
		for (UINT32 j = 0; j < 3; j++)
			draw_char(bi, h->initials[j], x0 + (2 + j) * cw, ry, scale, text);
		draw_number(bi, h->score, x0 + 6 * cw, ry, scale, text);
	}
}

#include "keyboard.h"
#include "ports.h"

#define KBD_DATA_PORT 0x60
#define KBD_STATUS_PORT 0x64

#define STATUS_OUT_FULL 0x01 // A byte is waiting in the data port
#define STATUS_AUX_DATA 0x20 // byte that came from mouse not keyboard

#define CODE_EXTENDED 0x100 // flag: The key came from after 0xE0

// SCANCODE set 1 -> letters. index = scancode, 0 not a letter.
static const char SC_LETTER[0x33] = {
	[0x10] = 'Q', [0x11] = 'W', [0x12] = 'E', [0x13] = 'R', [0x14] = 'T', 
	[0x15] = 'Y', [0x16] = 'U', [0x17] = 'I', [0x18] = 'O', [0x19] = 'P', 
	[0x1E] = 'A', [0x1F] = 'S', [0x20] = 'D', [0x21] = 'F', [0x22] = 'G', 
	[0x23] = 'H', [0x24] = 'J', [0x25] = 'K', [0x26] = 'L', [0x2C] = 'Z', 
	[0x2D] = 'X', [0x2E] = 'C', [0x2F] = 'V', [0x30] = 'B', [0x31] = 'N', 
	[0x32] = 'M',
};

void kbd_init(void) {
	// drain stale bytes (bounded, so a stuck controller cannot hang us)
	for(int i = 0; i < 32 && (inb(KBD_STATUS_PORT) & STATUS_OUT_FULL); i++){
		inb(KBD_DATA_PORT);
	}
}

static unsigned read_make_code(void) {
	static int extended  = 0;
	uint8_t status = inb(KBD_STATUS_PORT);
	if(!(status & STATUS_OUT_FULL)) return 0;

	uint8_t sc = inb(KBD_DATA_PORT);
	if (status & STATUS_AUX_DATA) return 0;

	if (sc == 0xE0) {extended = 1; return 0;}

	int ext = extended;
	extended = 0;

	if (sc & 0x80) return 0;
	if (sc == 0x00 || sc == 0xFA || sc == 0xFE) return 0; // error / ACK / resend
	
	return(unsigned) sc | (ext ? CODE_EXTENDED : 0u);

}

Key kbd_poll(void) {
	static int extended = 0; // last byte was the 0xE0 prefix
	uint8_t status = inb(KBD_STATUS_PORT);
	if(!(status & STATUS_OUT_FULL)) return KEY_NONE;

	uint8_t sc = inb(KBD_DATA_PORT);
	if(status & STATUS_AUX_DATA) return KEY_NONE;

	if (sc == 0xE0) {
		extended = 1;
		return KEY_NONE;
	}

	int ext = extended;
	extended = 0;

	if (sc & 0x80) return KEY_NONE; // bit 7 set = key release
	if (sc == 0x00 || sc == 0xFA || sc == 0xFE) return KEY_NONE; // error / ACK / resend

	if(ext){
		switch(sc){
			case 0x48: return KEY_UP;
			case 0x50: return KEY_DOWN;
			case 0x4B: return KEY_LEFT;
			case 0x4D: return KEY_RIGHT;
			case 0x1C: return KEY_ENTER;
			default: return KEY_OTHER;
		}
	}
	switch (sc) {
		case 0x11: return KEY_UP; 	// W
		case 0x1F: return KEY_DOWN; 	// S
		case 0x1E: return KEY_LEFT; 	// A
		case 0x20: return KEY_RIGHT;    // D
		case 0x1C: return KEY_ENTER;
		case 0x01: return KEY_ESC;
		case 0x39: return KEY_SPACE;
		default: return KEY_OTHER;
	}

}

int kbd_poll_char(void) {
	unsigned code = read_make_code();
	if (!code) return KC_NONE;

	unsigned sc = code & 0xFF;
	
	if (code & CODE_EXTENDED) {
		switch(sc){
			case 0x48: return KC_UP;
			case 0x50: return KC_DOWN;
			case 0x4B: return KC_LEFT;
			case 0x4D: return KC_RIGHT;
			case 0x1C: return KC_ENTER;
			default: return KC_NONE;
		}
	}
	if (sc == 0x1C) return KC_ENTER;
	if (sc == 0x0E) return KC_BACKSPACE;
	if (sc == 0x01) return KC_ESC;
	if (sc < sizeof(SC_LETTER)) return SC_LETTER[sc]; // 0 (KC_NONE) if it is not a letter.
	return KC_NONE;

	
}

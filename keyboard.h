#ifndef KEYBOARD_H
#define KEYBOARD_H

typedef enum {
	KEY_NONE = 0,
	KEY_UP,
	KEY_DOWN,
	KEY_LEFT,
	KEY_RIGHT,
	KEY_ENTER,
	KEY_ESC,
	KEY_SPACE,
	KEY_OTHER
} Key;

// Discard any bytes the controller is still holding from before boot.
void kbd_init(void);

// Returns key just pressed or KEY_NONE.
// // WASD is mapped to the arrow keys. Key releases are ignored.
Key kbd_poll(void);

// Text mode ( for entering initials) Non blocking. returns:
// A to Z a letter key, WASD are letters in this  space. Not arrows.
// KC_UP/DOWN/RIGHT/LEFT, KC_ENTER, KC_BACKSPACE, KC_ESC
// Do not call both functions. kbd_poll() limits to arrows at this time
enum {KC_NONE = 0, KC_BACKSPACE = 8, KC_ENTER = 10, KC_ESC = 27, KC_UP = 256, KC_DOWN, KC_LEFT, KC_RIGHT};

int kbd_poll_char(void);

#endif // KEYBOARD_H

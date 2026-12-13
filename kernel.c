#include "efi.h"
#include <stdint.h>
#include "gfx.h"
#include "keyboard.h"
#include "game.h"
#include "timer.h"
#include "hud.h"
#include "ports.h"
#include "ata.h"
#include "scores.h"

extern char __bss_start[], __bss_end[], __stack_top[];

static BootInfo g_boot;
static Game g;
static uint64_t next_tick;

typedef enum { STATE_TITLE, STATE_PLAYING,STATE_INITIALS, STATE_DEAD } State;

static char 	init_letters[3];
static		UINT32 init_slot;
static uint64_t entry_ready_at;

static char cycle_letter(char c, int d){
	return(char)('A' + ((c-'A') + d + 26) % 26);
}


void kmain(BootInfo *bi);

// Simple helper to draw a pixel on a linear framebuffer (32 bit RGB/BRG format)

__attribute__((naked,section(".text.entry")))
void _start(void) {
	//Clear Screen
	__asm__ volatile (
			"cli\n"
			"lea __stack_top(%rip), %rsp\n"
			"xor %ebp, %ebp\n"
			"call kmain\n"
			"1: hlt\n"
			"jmp 1b\n"
			);
	
	
}

static void exit_machine(void){
	// Ask the firmware to power off
	if(g_boot.RuntimeServices && g_boot.RuntimeServices->ResetSystem)
		g_boot.RuntimeServices->ResetSystem(EfiResetShutdown, 0, 0, 0);

	// Fallback ACPI power off ports
	outw(0x604, 0x2000);
	outw(0xB004, 0x2000);

	// Last resort reset the CPU through keyboard controller
	outb(0x64, 0xFE);
	for(;;) __asm__ volatile("cli; hlt");
}

static UINT32 menu_move(UINT32 sel, Key k){
	if(k == KEY_UP) return (sel + MENU_ITEMS - 1) % MENU_ITEMS;
	if(k == KEY_DOWN) return (sel + 1) % MENU_ITEMS;
	return sel;
}

static void start_game(void){
	game_init(&g, &g_boot);
	game_draw_board(&g, &g_boot);
	hud_init(&g, &g_boot);
	next_tick = timer_ms() + game_tick_ms(&g);
}

void kmain(BootInfo *bi){
	for (volatile char *p = __bss_start; p < __bss_end; p++) *p = 0;
	g_boot.FrameBufferBase 	= bi->FrameBufferBase;
	g_boot.Width		= bi->Width;
	g_boot.Height		= bi->Height;
	g_boot.Pitch		= bi->Pitch;
	g_boot.MemoryMap	= bi->MemoryMap;
	g_boot.MemoryMapSize	= bi->MemoryMapSize;
	g_boot.DescriptorSize	= bi->DescriptorSize;
	g_boot.PixelFormat	= bi->PixelFormat;

	kbd_init();
	timer_init();
	ata_init(2048);
	scores_init();

	State state = STATE_TITLE;
	UINT32 sel = MENU_PLAY;
	show_splash(&g_boot, sel);
	for(;;){
		Key k = KEY_NONE;
		int ch = KC_NONE;
		if (state == STATE_INITIALS) ch = kbd_poll_char();
		else k = kbd_poll();
		switch(state){
			case STATE_TITLE: {
				UINT32 prev = sel;
				sel = menu_move(sel, k);
				if(sel != prev) splash_select(&g_boot, sel);

				if(k == KEY_ENTER){
					if (sel == MENU_EXIT) exit_machine();
					start_game();
					state = STATE_PLAYING;
				}
				break;
			}
			case STATE_PLAYING:{
				if(k != KEY_NONE) game_input(&g, k);
				
				uint64_t now = timer_ms();
				if(now >= next_tick){
					game_step(&g);
					if(g.alive){
						game_draw_update(&g, &g_boot);
						hud_update(&g, &g_boot);
						next_tick = now + game_tick_ms(&g);
					} else {
						sel = MENU_PLAY;
						if(scores_rank_for(g.score) >= 0) {
							init_letters[0] = init_letters[1] = init_letters[2] = 'A';
							init_slot = 0;
							entry_ready_at = timer_ms() + 500;
							game_draw_entry(&g, &g_boot, init_letters, init_slot);
							state = STATE_INITIALS;
						} else {
							game_draw_dead(&g, &g_boot, sel);
							state = STATE_DEAD;
						}
					}
				}
				break;
			}
				
			case STATE_INITIALS: {
				if (timer_ms() < entry_ready_at) break;
				int changed = 1;
				if (ch >= 'A' && ch <= 'Z'){
					init_letters[init_slot] = (char)ch;
					if (init_slot < 2) init_slot++;
				} else if (ch == KC_UP) init_letters[init_slot] = cycle_letter(init_letters[init_slot], 1);
				else if (ch == KC_DOWN) init_letters[init_slot] = cycle_letter(init_letters[init_slot], - 1);
				else if (ch == KC_LEFT) {if(init_slot > 0) init_slot--;}
				else if (ch == KC_RIGHT) {if(init_slot < 2) init_slot++;}
				else if (ch == KC_BACKSPACE){
					if(init_slot > 0) init_slot--;
					init_letters[init_slot] = 'A';
				} else if (ch == KC_ENTER) {
					scores_add(g.score, init_letters);
					sel = MENU_PLAY;
					game_draw_dead(&g, &g_boot, sel);
					state = STATE_DEAD;
					break;
				} else changed = 0;

				if (changed) game_draw_entry(&g, &g_boot, init_letters, init_slot);
				break;

			}
			case STATE_DEAD: {
				UINT32 prev = sel;
				sel = menu_move(sel, k);
				if(sel != prev) game_draw_dead_menu(&g_boot, sel);

				if (k == KEY_ENTER){
					if(sel == MENU_EXIT) exit_machine();
					start_game();
					state = STATE_PLAYING;
			}
			break;
		}
		}
	}
}



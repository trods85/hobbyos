#ifndef SCORES_HEADER_H
#define SCORES_HEADER_H

#include <stdint.h>

#define HS_COUNT 3

typedef struct {
	uint32_t score;
	char initials[3];
} HighScore;

// scores_addd() results
enum {SCORE_NO_RANK = -1, SCORE_SAVED = 0, SCORE_SAVE_FAILED = 1};

//Load the table from disk. Call after ata_init9). If there is no disk, or the
//saved block is missing or damaged in ANY way, the table simply starts empty.
void scores_init(void);

// Rank 0 = best, this score would take, or -1 if it doesn't make the table
int scores_rank_for(uint32_t score);

//insert a qualifying score and save it. The in-memory table is updated 
// even if the disk write fails, so the game still shows it for this session.
int scores_add(uint32_t score, const char initials[3]);

const HighScore *scores_get(uint32_t rank);

#endif

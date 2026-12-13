#include "scores.h"
#include "ata.h"
#include <stddef.h>

#define SCORES_MAGIC 	0x534B4E53u // stored little endian, so the bytes on disk read 'S' 'N' 'K' 'S'
#define SCORES_VERSION	1
#define SAVE_LBA	0


typedef struct {
	uint32_t magic; 	// Tells us this sector is ours
	uint16_t version; 	// Lets format change later.
	uint16_t count;		// always HS_COUNT
	struct {uint32_t score; char initials[3]; uint8_t pad;} e[HS_COUNT];
	uint32_t checksum;
} __attribute__((packed)) ScoreBlock;

_Static_assert(sizeof(ScoreBlock) == 36, "ScoreBlock layout changed");
_Static_assert(sizeof(ScoreBlock) <= ATA_SECTOR_SIZE, "ScoreBlock must fit in one sector");

// Sector buffers live in .bss (not the stack), 4 bytes aligned for the ATA word transfers.
static union{uint8_t raw[ATA_SECTOR_SIZE]; ScoreBlock blk;} sec __attribute__((aligned(4)));
static union{uint8_t raw[ATA_SECTOR_SIZE]; ScoreBlock blk;} verify __attribute__((aligned(4)));

static HighScore table[HS_COUNT];

//
//  Helpers
//

static uint32_t crc32(const uint8_t *p, uint32_t n){
	uint32_t c = 0xFFFFFFFFu;
	for (uint32_t i = 0; i < n; i++){
		c ^=p[i];
		for (int k = 0; k < 8; k++)
			c = (c >> 1)^(0xEDB88320u & (0u - (c & 1u)));
	}
	return ~c;
}

// Never trust bytes that came off a disk: anything  that isn't A-Z becomes '_'
static char clean_initial(char c){
	return (c >= 'A' && c <= 'Z')? c:'_';
}

static void clear_table(void){
	for(uint32_t i = 0; i < HS_COUNT; i++){
		table[i].score = 0;
		for(int j = 0; j < 3; j++) table[i].initials[j] = '_';
	}
}

static int block_valid(const ScoreBlock *b){
	if(b->magic != SCORES_MAGIC) return 0;
	if(b->version != SCORES_VERSION) return 0;
	if(b->count != HS_COUNT) return 0;
	if(crc32((const uint8_t *)b, offsetof(ScoreBlock, checksum)) != b->checksum) return 0;

	for(uint32_t i = 1; i < HS_COUNT; i++) // sort best first
		if (b->e[i].score > b->e[i - 1].score) return 0;
	return 1;
}

static int save_table(void){
	for (uint32_t i = 0; i < ATA_SECTOR_SIZE; i++) sec.raw[i] = 0;

	ScoreBlock *b = &sec.blk;
	b->magic = SCORES_MAGIC;
	b->version = SCORES_VERSION;
	b->count = HS_COUNT;
	for (uint32_t i = 0; i < HS_COUNT; i++) {
		b->e[i].score = table[i].score;
		for (int j = 0; j < 3; j++) b->e[i].initials[j] = table[i].initials[j];
		b->e[i].pad = 0;
	}
	b->checksum = crc32(sec.raw, offsetof(ScoreBlock, checksum));

	if(ata_write(SAVE_LBA, sec.raw) != 0) return -1;

	if (ata_read(SAVE_LBA, verify.raw) != 0) return -1;
	for(uint32_t i = 0; i < sizeof(ScoreBlock); i++)
		if(sec.raw[i] != verify.raw[i]) return -1;
	return 0;
}

//
//	Public!!!!!!!!!
//

void scores_init(void){
	clear_table();

	if(ata_read(SAVE_LBA, sec.raw) != 0) return;
	if (!block_valid(&sec.blk)) return;

	for (uint32_t i = 0; i < HS_COUNT; i++){
		table[i].score = sec.blk.e[i].score;
		for (int j = 0; j < 3; j++)
			table[i].initials[j] = clean_initial(sec.blk.e[i].initials[j]);
	}
}

int scores_rank_for(uint32_t score) {
	if (score == 0) return -1;
	for (uint32_t i = 0; i < HS_COUNT; i++)
		if(score > table[i].score) return(int)i; // ties rank below the existing entry
	return -1;
}

int scores_add(uint32_t score, const char initials[3]){
	int rank = scores_rank_for(score);
	if(rank < 0) return SCORE_NO_RANK;

	for (int i = HS_COUNT - 1; i > rank; i--) { // Lower scores than this move down
		table[i].score = table[i-1].score;
		for (int j = 0; j < 3; j++) table[i].initials[j] = table[i-1].initials[j];
	}
	table[rank].score = score;
	for (int j = 0; j < 3; j++) table[rank].initials[j] = clean_initial(initials[j]);

	return save_table() == 0 ? SCORE_SAVED : SCORE_SAVE_FAILED;
}

const HighScore *scores_get(uint32_t rank){
	return rank < HS_COUNT ? & table[rank] : (const HighScore *)0;
}


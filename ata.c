#include "ata.h"
#include "ports.h"

#define ATA_DATA 	0x1F0
#define ATA_COUNT 	0x1F2
#define ATA_LBA_LO 	0x1F3
#define ATA_LBA_MID 	0x1F4
#define ATA_LBA_HI 	0x1F5
#define ATA_DRIVE	0x1F6
#define ATA_STATUS	0x1F7
#define ATA_ALT		0x3F6

#define ST_ERR		0x01
#define ST_DRQ		0x08
#define ST_DF		0x20
#define ST_BSY		0x80

#define CMD_READ	0x20
#define CMD_WRITE	0x30
#define CMD_FLUSH	0xE7
#define CMD_IDENTIFY	0xEC

#define TIMEOUT		1000000u

static int selected = -1; // 0 = master, 1 = slave, -1 = none
static uint32_t total_sectors;

static void delay_400ns(void){
	for(int i = 0; i < 4; i++) inb(ATA_ALT);
}

static int wait_not_busy(void){
	for(uint32_t i = 0; i < TIMEOUT; i++)
		if(!(inb(ATA_STATUS) & ST_BSY)) return 0;
	return -1;
}

static int wait_drq(void) {
	for(uint32_t i = 0; i < TIMEOUT; i++){
		uint8_t s = inb(ATA_STATUS);
		if (s & (ST_ERR | ST_DF)) return -1;
		if (!(s & ST_BSY) && (s & ST_DRQ)) return 0;
	}
	return -1;
}

static uint32_t identify(int slave){
	outb(ATA_DRIVE, (uint8_t)(0xA0 | (slave << 4)));
	delay_400ns();

	outb(ATA_COUNT, 0);
	outb(ATA_LBA_LO, 0);
	outb(ATA_LBA_MID, 0);
	outb(ATA_LBA_HI, 0);
	outb(ATA_STATUS, CMD_IDENTIFY);
	delay_400ns();

	uint8_t s = inb(ATA_STATUS);
	if(s == 0x00 || s == 0xFF) return 0;

	if (wait_not_busy() != 0) return 0;
	if (inb(ATA_LBA_MID) || inb(ATA_LBA_HI)) return 0;
	if (wait_drq() != 0) return 0;

	uint16_t id[256];
	for(int i = 0; i < 256; i++) id[i] = inb(ATA_DATA);

	return ((uint32_t)id[61] << 16) | id[60]; // words 60 to 61: total addressable sectors.
}

int ata_init(uint32_t expected_sectors){
	selected = -1;
	for (int slave = 0; slave < 2; slave++){
		uint32_t n = identify(slave);
		if (n!= 0 && n == expected_sectors){ // only accept the disk made for this 
			selected = slave;
			total_sectors = n;
			return 0;
		}
	}
	return -1;
}

uint32_t ata_sectors (void) {
	return selected < 0 ? 0: total_sectors;
}

static int setup_io(uint32_t lba, uint8_t cmd) {
	if (selected < 0 || lba >= total_sectors) return -1;

	if (wait_not_busy() != 0) return -1;
	outb(ATA_DRIVE, (uint8_t)(0xE0 | (selected << 4) | ((lba >> 24) & 0x0F)));
	delay_400ns();
	outb(ATA_COUNT, 1);
	outb(ATA_LBA_LO, (uint8_t)(lba));
	outb(ATA_LBA_MID, (uint8_t)(lba >> 8));
	outb(ATA_LBA_HI, (uint8_t)(lba >> 16));
	outb(ATA_STATUS, cmd);
	return 0;
}

int ata_read(uint32_t lba, void *buf){
	if (setup_io(lba, CMD_READ) != 0) return -1;
	if (wait_drq() != 0) return -1;

	uint16_t *p = (uint16_t *)buf;
	for (int i = 0; i < 256; i++) p[i] = inw(ATA_DATA);
	return 0;
}

int ata_write(uint32_t lba, const void *buf){
	if (setup_io(lba, CMD_WRITE) != 0 ) return -1;
	if (wait_drq() != 0) return -1;

	const uint16_t *p = (uint16_t *)buf;
	for (int i = 0; i < 256; i++) outw(ATA_DATA, p[i]);

	outb(ATA_STATUS, CMD_FLUSH);
	return wait_not_busy();
}

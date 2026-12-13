#ifndef ATA_H
#define ATA_H

#define ATA_SECTOR_SIZE 512

#include <stdint.h>

int ata_init(uint32_t expected_sectors);

uint32_t ata_sector(void);


int ata_read(uint32_t lba, void *buf);
int ata_write(uint32_t lba, const void *buf);

#endif // ATA_H

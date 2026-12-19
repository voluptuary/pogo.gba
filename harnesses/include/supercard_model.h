#ifndef SUPERCARD_MODEL_H
#define SUPERCARD_MODEL_H
#include <stddef.h>
#include <stdint.h>

typedef enum {
    SUPERCARD_MODE_FIRMWARE = 0,
    SUPERCARD_MODE_SDRAM = 1
} SuperCardMapMode;


/* SD fault injection (POGO_SD_FAULT in the runners; default none).
 * Mirrors the fault vocabulary of the DSSMM boot harnesses. */
enum {
    POGO_SD_FAULT_NONE = 0,
    POGO_SD_FAULT_NOCARD = 1,    /* card never ready */
    POGO_SD_FAULT_TIMEOUT = 2,   /* ready, but data never arrives */
    POGO_SD_FAULT_CORRUPT = 3,   /* data blocks byte-flipped */
    POGO_SD_FAULT_PERIODIC = 4,  /* every param-th data transfer fails */
};

typedef enum {
    SUPERCARD_BOARD_LITE = 0,
    SUPERCARD_BOARD_SD = 1,
    SUPERCARD_BOARD_CHIS = 2
} SuperCardBoard;

typedef struct {
    uint8_t *cart;
    size_t cart_size;
    uint8_t *sdram;
    size_t sdram_size;
    const char *sd_path;
    SuperCardMapMode mode;
    int sd_interface;
    int write_access;
    unsigned mode_magic_writes;
    unsigned mode_value_writes;
    uint16_t pending_mode;
    uint16_t sd_command_writes[48];
    size_t sd_command_write_count;
    uint8_t sd_response[136]; /* Native response bits after the start bit. */
    size_t sd_response_length;
    size_t sd_response_bit;
    uint64_t sd_commands_decoded;
    uint64_t sd_command_crc_errors; /* commands whose CRC7 byte was wrong */
    uint64_t sd_acmd_without_cmd55; /* ACMD41/ACMD23 sent without CMD55 */
    int sd_strict;                  /* reject bad-CRC commands like a real card */
    uint64_t sd_responses_issued;
    uint64_t sd_response_bits_read;
    uint8_t sd_last_command;
    uint32_t sd_last_argument;
    int sd_application_command;
    uint8_t sd_data_buffer[520];
    uint32_t sd_data_lba;
    size_t sd_data_offset;
    unsigned sd_data_port_phase;
    int sd_data_active;
    int sd_data_token_pending;
    unsigned sd_data_token_delay;
    int sd_single_block;
    uint64_t sd_data_blocks_loaded;
    uint64_t sd_data_load_failures;
    uint64_t sd_data_token_polls;
    uint64_t sd_read_commands;
    uint64_t sd_stop_commands;
    uint8_t sd_write_buffer[520];
    size_t sd_write_offset;
    uint32_t sd_write_lba;
    int sd_write_active;
    int sd_write_payload_active;
    uint8_t sd_write_response_bit;
    uint64_t sd_write_commands;
    uint64_t sd_write_blocks;
    uint64_t sd_write_failures;
    unsigned sd_fault_mode;
    unsigned sd_fault_param;
    SuperCardBoard board;
    uint8_t chis_nor_map[8];
    unsigned chis_nor_map_cursor;
    uint64_t chis_nor_map_writes;
} SuperCardModel;

void supercard_reset(SuperCardModel *model);
int supercard_write(SuperCardModel *model, uint32_t address, uint16_t value);
int supercard_store_memory(SuperCardModel *model, uint32_t address,
                           uint32_t width, uint32_t value);
int supercard_read(SuperCardModel *model, uint32_t address, uint32_t width,
                   uint32_t *value);
int supercard_sd_command_write(SuperCardModel *model, uint32_t address,
                               uint32_t width, uint32_t value);
int supercard_sd_data_write(SuperCardModel *model, uint32_t address,
                            uint32_t width, uint32_t value);
int supercard_sd_decode_command(const uint16_t *writes, size_t write_count,
                               uint8_t command[6]);
void supercard_set_payload(SuperCardModel *model, uint32_t offset,
                           const uint8_t *data, size_t size);
int supercard_sd_read(SuperCardModel *model, uint32_t lba,
                      uint8_t *buffer, size_t blocks);
int supercard_sd_write(SuperCardModel *model, uint32_t lba,
                       const uint8_t *buffer, size_t blocks);
#endif

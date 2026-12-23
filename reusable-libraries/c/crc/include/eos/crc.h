/**
 * @file crc.h
 * @brief Parametric CRC engine (Rocksoft model) with optional table-driven speed-up.
 *
 * A CRC is the remainder of a polynomial division over GF(2). The Rocksoft model names the six
 * knobs that distinguish published CRCs (see README.md). One context type serves both the
 * bit-at-a-time engine (no tables, any parameters) and the table-driven one.
 *
 * Freestanding-safe, no dynamic allocation, no global mutable state.
 */
#ifndef EOS_CRC_H
#define EOS_CRC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "eos/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Parameters of one CRC algorithm (Rocksoft model). */
typedef struct eos_crc_params {
    uint8_t width;   /**< CRC size in bits, 1..32. */
    bool refin;      /**< true: each input byte is processed least-significant bit first. */
    bool refout;     /**< true: the final register is bit-reversed relative to MSB-first order. */
    uint32_t poly;   /**< Generator without its top term, MSB-first (e.g. 0x04C11DB7). */
    uint32_t init;   /**< Register value before the first bit, MSB-first. */
    uint32_t xorout; /**< XORed onto the result after reflection. */
} eos_crc_params_t;

/** Layout of the lookup table attached to a preset. */
typedef enum eos_crc_table_kind {
    EOS_CRC_TABLE_NONE = 0, /**< no table: bit-at-a-time. */
    EOS_CRC_TABLE_NIBBLE,   /**< uint32_t[16], reflected input only, two lookups per byte. */
    EOS_CRC_TABLE_U8,       /**< uint8_t[256], width <= 8. */
    EOS_CRC_TABLE_U16,      /**< uint16_t[256], width <= 16. */
    EOS_CRC_TABLE_U32       /**< uint32_t[256], any width. */
} eos_crc_table_kind_t;

/**
 * A named algorithm plus (optionally) its lookup table. The library's presets keep their tables
 * in read-only memory (flash). You can also fill a table in RAM with eos_crc_table_generate()
 * and describe it with your own preset.
 */
typedef struct eos_crc_preset {
    const char *name;          /**< catalogue name; may be NULL in user presets. */
    eos_crc_params_t params;   /**< the algorithm. */
    eos_crc_table_kind_t kind; /**< element type of @p table. */
    const void *table;         /**< NULL if and only if kind is EOS_CRC_TABLE_NONE. */
    uint32_t check;            /**< CRC of the nine ASCII bytes "123456789" (informative). */
} eos_crc_preset_t;

/** Running CRC state. Caller-owned; initialise before use. Members are private. */
typedef struct eos_crc {
    eos_crc_params_t params;
    eos_crc_table_kind_t kind;
    const void *table;
    uint32_t reg;   /* bit-reversed when params.refin, MSB-first otherwise */
    uint32_t rpoly; /* poly reversed over `width` bits */
} eos_crc_t;

/** @name Presets (each has a const lookup table)
 *  Link with -fdata-sections -Wl,--gc-sections to drop the tables you do not reference.
 *  @{ */
extern const eos_crc_preset_t eos_crc_8_smbus;            /**< CRC-8/SMBUS, poly 0x07. */
extern const eos_crc_preset_t eos_crc_8_maxim;            /**< CRC-8/MAXIM-DOW (1-Wire). */
extern const eos_crc_preset_t eos_crc_15_can;             /**< CRC-15/CAN (classic CAN). */
extern const eos_crc_preset_t eos_crc_16_ccitt_false;     /**< CRC-16/CCITT-FALSE (IBM-3740). */
extern const eos_crc_preset_t eos_crc_16_xmodem;          /**< CRC-16/XMODEM. */
extern const eos_crc_preset_t eos_crc_16_kermit;          /**< CRC-16/KERMIT. */
extern const eos_crc_preset_t eos_crc_16_modbus;          /**< CRC-16/MODBUS. */
extern const eos_crc_preset_t eos_crc_16_arc;             /**< CRC-16/ARC. */
extern const eos_crc_preset_t eos_crc_32_iso_hdlc;        /**< CRC-32 (Ethernet, zlib). */
extern const eos_crc_preset_t eos_crc_32c;                /**< CRC-32C (Castagnoli). */
extern const eos_crc_preset_t eos_crc_32_iso_hdlc_nibble; /**< CRC-32 with a 64-byte table. */
/** @} */

/**
 * @brief Start a bit-at-a-time CRC. The parameters are copied into the context.
 * @return EOS_OK; EOS_ERR_ARG for NULL, width outside 1..32, or poly/init/xorout wider than width.
 * @note O(width) worst case (bit reversal). Non-blocking, ISR-safe.
 */
eos_status_t eos_crc_init(eos_crc_t *crc, const eos_crc_params_t *params);

/**
 * @brief Start a CRC that uses the preset's lookup table. The table must outlive the context.
 * @return EOS_OK; EOS_ERR_ARG for NULL, bad parameters, unknown kind or a table pointer that does
 *         not match the kind; EOS_ERR_UNSUPPORTED if the table layout cannot serve the
 *         parameters (nibble with refin false, MSB-first with width < 8, entries too narrow).
 * @note ISR-safe.
 */
eos_status_t eos_crc_init_table(eos_crc_t *crc, const eos_crc_preset_t *preset);

/**
 * @brief Return an initialised context to its starting value.
 * @return EOS_OK; EOS_ERR_ARG for NULL; EOS_ERR_STATE if the context is zeroed (never set up).
 */
eos_status_t eos_crc_reset(eos_crc_t *crc);

/**
 * @brief Feed bytes. Splitting a message into several calls gives the same result as one call.
 * @param data may be NULL only when @p len is 0.
 * @return EOS_OK, EOS_ERR_ARG, or EOS_ERR_STATE (zeroed context).
 * @note O(len). ISR-safe, but the time grows with len. One caller per context at a time.
 */
eos_status_t eos_crc_update(eos_crc_t *crc, const void *data, size_t len);

/**
 * @brief Read the CRC of everything fed so far. Does not modify the context.
 * @return EOS_OK, EOS_ERR_ARG, or EOS_ERR_STATE (zeroed context).
 * @note O(width). ISR-safe.
 */
eos_status_t eos_crc_final(const eos_crc_t *crc, uint32_t *out);

/** @brief One-shot bit-at-a-time CRC: init, update, final. @p out is untouched on error. */
eos_status_t eos_crc_compute(const eos_crc_params_t *params, const void *data, size_t len,
                             uint32_t *out);

/** @brief One-shot table-driven CRC: init_table, update, final. @p out is untouched on error. */
eos_status_t eos_crc_compute_table(const eos_crc_preset_t *preset, const void *data, size_t len,
                                   uint32_t *out);

/**
 * @brief Fill a 256-entry table for use with EOS_CRC_TABLE_U32.
 * @return EOS_OK; EOS_ERR_ARG for NULL or bad parameters; EOS_ERR_UNSUPPORTED for MSB-first
 *         algorithms narrower than 8 bits.
 * @note O(256 * 8). Costs 1 KiB of RAM; generate once, before the table is shared.
 */
eos_status_t eos_crc_table_generate(const eos_crc_params_t *params, uint32_t table[256]);

#ifdef __cplusplus
}
#endif

#endif /* EOS_CRC_H */

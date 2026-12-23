/* CRC engine. See include/eos/crc.h for the contract. */
#include "eos/crc.h"

static uint32_t width_mask(uint8_t width)
{
    /* A shift by 32 is undefined behaviour, so the full-width mask is a special case. */
    return (width >= 32u) ? UINT32_MAX : ((UINT32_C(1) << width) - 1u);
}

static uint32_t reflect(uint32_t value, uint8_t width)
{
    uint32_t out = 0u;
    for (uint8_t i = 0u; i < width; i++) {
        out = (out << 1) | ((value >> i) & 1u);
    }
    return out;
}

static bool params_valid(const eos_crc_params_t *p)
{
    if ((p == NULL) || (p->width < 1u) || (p->width > 32u)) {
        return false;
    }
    const uint32_t outside = ~width_mask(p->width);
    return ((p->poly | p->init | p->xorout) & outside) == 0u;
}

/* LSB-first: the register is stored reversed, so data and register shift the same way. */
static uint32_t bits_reflected(uint32_t reg, uint32_t rpoly, uint8_t byte)
{
    reg ^= byte; /* valid even for width < 8: the extra bits are shifted out below */
    for (int i = 0; i < 8; i++) {
        reg = ((reg & 1u) != 0u) ? ((reg >> 1) ^ rpoly) : (reg >> 1);
    }
    return reg;
}

/* MSB-first, one input bit at a time so that widths below 8 need no special alignment. */
static uint32_t bits_normal(uint32_t reg, const eos_crc_params_t *p, uint8_t byte)
{
    const uint32_t mask = width_mask(p->width);
    for (int i = 7; i >= 0; i--) {
        const uint32_t top = (reg >> (p->width - 1u)) & 1u;
        const uint32_t in = ((uint32_t)byte >> i) & 1u;
        reg = (reg << 1) & mask;
        if ((top ^ in) != 0u) {
            reg ^= p->poly;
        }
    }
    return reg;
}


/* One loop per element type: `kind` is tested once per call, not once per byte. */
#define DEFINE_BYTE_LOOPS(suffix, type)                                                        \
    static uint32_t reflected_##suffix(uint32_t reg, const type *t, const uint8_t *p, size_t n) \
    {                                                                                          \
        for (size_t i = 0u; i < n; i++) {                                                      \
            reg = (uint32_t)t[(reg ^ p[i]) & 0xFFu] ^ (reg >> 8);                              \
        }                                                                                      \
        return reg;                                                                            \
    }                                                                                          \
    static uint32_t normal_##suffix(uint32_t reg, const type *t, const uint8_t *p, size_t n,   \
                                    uint8_t width)                                             \
    {                                                                                          \
        const uint32_t mask = width_mask(width);                                               \
        for (size_t i = 0u; i < n; i++) {                                                      \
            const uint32_t index = ((reg >> (width - 8u)) ^ p[i]) & 0xFFu;                     \
            reg = (uint32_t)t[index] ^ ((reg << 8) & mask);                                    \
        }                                                                                      \
        return reg;                                                                            \
    }

DEFINE_BYTE_LOOPS(u8, uint8_t)
DEFINE_BYTE_LOOPS(u16, uint16_t)
DEFINE_BYTE_LOOPS(u32, uint32_t)

static uint32_t nibble_reflected(uint32_t reg, const uint32_t *t, const uint8_t *p, size_t n)
{
    for (size_t i = 0u; i < n; i++) {
        reg ^= p[i];
        reg = t[reg & 0x0Fu] ^ (reg >> 4);
        reg = t[reg & 0x0Fu] ^ (reg >> 4);
    }
    return reg;
}

static uint32_t start_value(const eos_crc_params_t *p)
{
    return p->refin ? reflect(p->init, p->width) : p->init;
}

eos_status_t eos_crc_init(eos_crc_t *crc, const eos_crc_params_t *params)
{
    if ((crc == NULL) || !params_valid(params)) {
        return EOS_ERR_ARG;
    }
    crc->params = *params;
    crc->kind = EOS_CRC_TABLE_NONE;
    crc->table = NULL;
    crc->rpoly = reflect(params->poly, params->width);
    crc->reg = start_value(params);
    return EOS_OK;
}

static eos_status_t check_table(const eos_crc_preset_t *preset)
{
    const eos_crc_params_t *p = &preset->params;
    const bool has_table = preset->table != NULL;

    if (((unsigned)preset->kind > (unsigned)EOS_CRC_TABLE_U32) ||
        (has_table != (preset->kind != EOS_CRC_TABLE_NONE))) {
        return EOS_ERR_ARG;
    }
    if (((preset->kind == EOS_CRC_TABLE_NIBBLE) && !p->refin) ||
        ((preset->kind == EOS_CRC_TABLE_U8) && (p->width > 8u)) ||
        ((preset->kind == EOS_CRC_TABLE_U16) && (p->width > 16u)) ||
        ((preset->kind != EOS_CRC_TABLE_NONE) && !p->refin && (p->width < 8u))) {
        return EOS_ERR_UNSUPPORTED;
    }
    return EOS_OK;
}

eos_status_t eos_crc_init_table(eos_crc_t *crc, const eos_crc_preset_t *preset)
{
    if ((crc == NULL) || (preset == NULL) || !params_valid(&preset->params)) {
        return EOS_ERR_ARG;
    }
    eos_status_t st = check_table(preset);
    if (st != EOS_OK) {
        return st;
    }
    st = eos_crc_init(crc, &preset->params);
    if (st == EOS_OK) {
        crc->kind = preset->kind;
        crc->table = preset->table;
    }
    return st;
}

eos_status_t eos_crc_reset(eos_crc_t *crc)
{
    if (crc == NULL) {
        return EOS_ERR_ARG;
    }
    if (crc->params.width == 0u) {
        return EOS_ERR_STATE;
    }
    crc->reg = start_value(&crc->params);
    return EOS_OK;
}

eos_status_t eos_crc_update(eos_crc_t *crc, const void *data, size_t len)
{
    if ((crc == NULL) || ((data == NULL) && (len != 0u))) {
        return EOS_ERR_ARG;
    }
    if (crc->params.width == 0u) {
        return EOS_ERR_STATE;
    }
    if (len == 0u) {
        return EOS_OK; /* also avoids arithmetic on a NULL pointer */
    }

    const uint8_t *p = data;
    const eos_crc_params_t *m = &crc->params;
    uint32_t reg = crc->reg;

    switch (crc->kind) {
    case EOS_CRC_TABLE_NONE:
        for (size_t i = 0u; i < len; i++) {
            reg = m->refin ? bits_reflected(reg, crc->rpoly, p[i]) : bits_normal(reg, m, p[i]);
        }
        break;
    case EOS_CRC_TABLE_NIBBLE:
        reg = nibble_reflected(reg, crc->table, p, len);
        break;
    case EOS_CRC_TABLE_U8:
        reg = m->refin ? reflected_u8(reg, crc->table, p, len)
                       : normal_u8(reg, crc->table, p, len, m->width);
        break;
    case EOS_CRC_TABLE_U16:
        reg = m->refin ? reflected_u16(reg, crc->table, p, len)
                       : normal_u16(reg, crc->table, p, len, m->width);
        break;
    case EOS_CRC_TABLE_U32:
        reg = m->refin ? reflected_u32(reg, crc->table, p, len)
                       : normal_u32(reg, crc->table, p, len, m->width);
        break;
    default:
        return EOS_ERR_STATE; /* corrupted context */
    }
    crc->reg = reg;
    return EOS_OK;
}

eos_status_t eos_crc_final(const eos_crc_t *crc, uint32_t *out)
{
    if ((crc == NULL) || (out == NULL)) {
        return EOS_ERR_ARG;
    }
    if (crc->params.width == 0u) {
        return EOS_ERR_STATE;
    }
    uint32_t value = crc->reg;
    /* The register is already reversed when refin is set; reverse only on a mismatch. */
    if (crc->params.refin != crc->params.refout) {
        value = reflect(value, crc->params.width);
    }
    *out = (value ^ crc->params.xorout) & width_mask(crc->params.width);
    return EOS_OK;
}

static eos_status_t run(eos_crc_t *crc, const void *data, size_t len, uint32_t *out)
{
    if (out == NULL) {
        return EOS_ERR_ARG;
    }
    const eos_status_t st = eos_crc_update(crc, data, len);
    return (st == EOS_OK) ? eos_crc_final(crc, out) : st;
}

eos_status_t eos_crc_compute(const eos_crc_params_t *params, const void *data, size_t len,
                             uint32_t *out)
{
    eos_crc_t crc;
    const eos_status_t st = eos_crc_init(&crc, params);
    return (st == EOS_OK) ? run(&crc, data, len, out) : st;
}

eos_status_t eos_crc_compute_table(const eos_crc_preset_t *preset, const void *data, size_t len,
                                   uint32_t *out)
{
    eos_crc_t crc;
    const eos_status_t st = eos_crc_init_table(&crc, preset);
    return (st == EOS_OK) ? run(&crc, data, len, out) : st;
}

eos_status_t eos_crc_table_generate(const eos_crc_params_t *params, uint32_t table[256])
{
    if (!params_valid(params) || (table == NULL)) {
        return EOS_ERR_ARG;
    }
    if (!params->refin && (params->width < 8u)) {
        return EOS_ERR_UNSUPPORTED;
    }
    /* Entry i is the register after feeding byte i into a zero register; CRC linearity makes
     * that all a byte-wise update needs. */
    const uint32_t rpoly = reflect(params->poly, params->width);
    for (uint32_t i = 0u; i < 256u; i++) {
        table[i] = params->refin ? bits_reflected(0u, rpoly, (uint8_t)i)
                                 : bits_normal(0u, params, (uint8_t)i);
    }
    return EOS_OK;
}

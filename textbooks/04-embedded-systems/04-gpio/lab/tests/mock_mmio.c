/* Register model behind mmio_read32()/mmio_write32(). See mock_mmio.h. Host only. */
#include "mock_mmio.h"

#include <string.h>

#include "mmio.h"

#define N_PORTS        8u
#define GPIO_BASE      0x40020000u
#define GPIO_STRIDE    0x400u
#define RCC_AHB1ENR_A  0x40023830u

enum { R_MODER = 0x00, R_OTYPER = 0x04, R_OSPEEDR = 0x08, R_PUPDR = 0x0C, R_IDR = 0x10,
       R_ODR = 0x14, R_BSRR = 0x18, R_LCKR = 0x1C, R_AFRL = 0x20, R_AFRH = 0x24 };

typedef struct {
    uint32_t moder, otyper, ospeedr, pupdr, odr, lckr, afr[2];
    uint16_t ext_mask, ext_level;
    uint16_t ever_low, ever_high;
    int8_t   af_at_entry[16];
} port_t;

static struct {
    uint32_t ahb1enr;
    port_t   port[N_PORTS];
    unsigned writes, bad_address, unclocked, odr_writes, readonly_writes, bsrr_writes;
} m;

static port_t *by_letter(char letter)
{
    unsigned i = (unsigned)(letter - 'A');
    return &m.port[(i < N_PORTS) ? i : 0u];
}

/* 0 = released, 1 = drives low, 2 = drives high */
static int mcu_drive(const port_t *p, unsigned pin)
{
    if (((p->moder >> (2u * pin)) & 3u) != 1u) {
        return 0;
    }
    if (((p->odr >> pin) & 1u) == 0u) {
        return 1;
    }
    return ((p->otyper >> pin) & 1u) ? 0 : 2;
}

static int pad_level(const port_t *p, unsigned pin)
{
    const int d = mcu_drive(p, pin);
    if (d != 0) {
        return d == 2;
    }
    if ((p->ext_mask >> pin) & 1u) {
        return (p->ext_level >> pin) & 1u;
    }
    return ((p->pupdr >> (2u * pin)) & 3u) == 1u;   /* pull-up -> 1; pull-down or floating -> 0 */
}

/* Called after every accepted write: note what each pad is doing right now. */
static void record(port_t *p, uint32_t old_moder)
{
    for (unsigned pin = 0u; pin < 16u; pin++) {
        const int d = mcu_drive(p, pin);
        if (d == 1) { p->ever_low |= (uint16_t)(1u << pin); }
        if (d == 2) { p->ever_high |= (uint16_t)(1u << pin); }
        const uint32_t was = (old_moder >> (2u * pin)) & 3u;
        const uint32_t now = (p->moder >> (2u * pin)) & 3u;
        if (now == 2u && was != 2u) {
            p->af_at_entry[pin] = (int8_t)((p->afr[pin >> 3] >> (4u * (pin & 7u))) & 0xFu);
        }
    }
}

void mock_reset(void)
{
    memset(&m, 0, sizeof m);
    m.port[0].moder = 0xA8000000u; m.port[0].ospeedr = 0x0C000000u; m.port[0].pupdr = 0x64000000u;
    m.port[1].moder = 0x00000280u; m.port[1].ospeedr = 0x000000C0u; m.port[1].pupdr = 0x00000100u;
    for (unsigned i = 0u; i < N_PORTS; i++) {
        memset(m.port[i].af_at_entry, -1, sizeof m.port[i].af_at_entry);
    }
}

/* Returns the port for a GPIO address, sets *offset; NULL if the address is not a GPIO register. */
static port_t *decode(uintptr_t addr, unsigned *offset, unsigned *index)
{
    if (addr < GPIO_BASE || addr >= GPIO_BASE + N_PORTS * GPIO_STRIDE) {
        return NULL;
    }
    const unsigned rel = (unsigned)(addr - GPIO_BASE);
    *index = rel / GPIO_STRIDE;
    *offset = rel % GPIO_STRIDE;
    if (*offset > R_AFRH || (*offset & 3u) != 0u) {
        return NULL;
    }
    return &m.port[*index];
}

void mmio_write32(uintptr_t addr, uint32_t value)
{
    m.writes++;
    if (addr == RCC_AHB1ENR_A) {
        m.ahb1enr = value;
        return;
    }
    unsigned offset = 0u, index = 0u;
    port_t *p = decode(addr, &offset, &index);
    if (p == NULL) {
        m.bad_address++;
        return;
    }
    if (((m.ahb1enr >> index) & 1u) == 0u) {
        m.unclocked++;                       /* no clock: the write goes nowhere */
        return;
    }
    const uint32_t old_moder = p->moder;
    switch (offset) {
    case R_MODER:   p->moder = value; break;
    case R_OTYPER:  p->otyper = value & 0xFFFFu; break;
    case R_OSPEEDR: p->ospeedr = value; break;
    case R_PUPDR:   p->pupdr = value; break;
    case R_IDR:     m.readonly_writes++; break;
    case R_ODR:     m.odr_writes++; p->odr = value & 0xFFFFu; break;
    case R_BSRR:
        m.bsrr_writes++;
        p->odr = ((p->odr & ~(value >> 16)) | (value & 0xFFFFu)) & 0xFFFFu;   /* set wins */
        break;
    case R_LCKR:    p->lckr = value; break;  /* stored only: the lock is not modelled */
    case R_AFRL:    p->afr[0] = value; break;
    default:        p->afr[1] = value; break;
    }
    record(p, old_moder);
}

uint32_t mmio_read32(uintptr_t addr)
{
    if (addr == RCC_AHB1ENR_A) {
        return m.ahb1enr;
    }
    unsigned offset = 0u, index = 0u;
    const port_t *p = decode(addr, &offset, &index);
    if (p == NULL) {
        m.bad_address++;
        return 0u;
    }
    if (((m.ahb1enr >> index) & 1u) == 0u) {
        m.unclocked++;
        return 0u;
    }
    return mock_reg((char)('A' + index), offset);
}

uint32_t mock_ahb1enr(void) { return m.ahb1enr; }
void mock_set_ahb1enr(uint32_t value) { m.ahb1enr = value; }

uint32_t mock_reg(char port, unsigned offset)
{
    const port_t *p = by_letter(port);
    switch (offset) {
    case R_MODER:   return p->moder;
    case R_OTYPER:  return p->otyper;
    case R_OSPEEDR: return p->ospeedr;
    case R_PUPDR:   return p->pupdr;
    case R_IDR: {
        uint32_t idr = 0u;
        for (unsigned pin = 0u; pin < 16u; pin++) {
            const int analog = ((p->moder >> (2u * pin)) & 3u) == 3u;   /* Schmitt trigger off */
            if (!analog && pad_level(p, pin)) { idr |= 1u << pin; }
        }
        return idr;
    }
    case R_ODR:     return p->odr;
    case R_BSRR:    return 0u;               /* write-only */
    case R_LCKR:    return p->lckr;
    case R_AFRL:    return p->afr[0];
    case R_AFRH:    return p->afr[1];
    default:        return 0u;
    }
}

void mock_set_reg(char port, unsigned offset, uint32_t value)
{
    port_t *p = by_letter(port);
    switch (offset) {
    case R_MODER:   p->moder = value; break;
    case R_OTYPER:  p->otyper = value; break;
    case R_OSPEEDR: p->ospeedr = value; break;
    case R_PUPDR:   p->pupdr = value; break;
    case R_ODR:     p->odr = value & 0xFFFFu; break;
    case R_LCKR:    p->lckr = value; break;
    case R_AFRL:    p->afr[0] = value; break;
    case R_AFRH:    p->afr[1] = value; break;
    default: break;
    }
}

void mock_drive(char port, unsigned pin, int level)
{
    port_t *p = by_letter(port);
    const uint16_t bit = (uint16_t)(1u << pin);
    p->ext_mask |= bit;
    p->ext_level = level ? (uint16_t)(p->ext_level | bit) : (uint16_t)(p->ext_level & (uint16_t)~bit);
}

void mock_release(char port, unsigned pin)
{
    by_letter(port)->ext_mask &= (uint16_t)~(1u << pin);
}

int mock_pad(char port, unsigned pin) { return pad_level(by_letter(port), pin); }

unsigned mock_write_count(void) { return m.writes; }
unsigned mock_bad_address_count(void) { return m.bad_address; }
unsigned mock_unclocked_access_count(void) { return m.unclocked; }
unsigned mock_odr_write_count(void) { return m.odr_writes; }
unsigned mock_readonly_write_count(void) { return m.readonly_writes; }
unsigned mock_bsrr_write_count(void) { return m.bsrr_writes; }
uint16_t mock_ever_driven_low(char port) { return by_letter(port)->ever_low; }
uint16_t mock_ever_driven_high(char port) { return by_letter(port)->ever_high; }

int mock_af_when_entering_alternate(char port, unsigned pin)
{
    return by_letter(port)->af_at_entry[pin & 15u];
}

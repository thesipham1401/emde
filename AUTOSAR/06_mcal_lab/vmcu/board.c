/* board.c - the chips beside the SPI bench: three L9966 wired to MCU pins by the nets of the bench's
 * Vmcu_ChipBoard (generated Bench_Cfg.c), and the sensors on their IO pins.
 * CHIP IN nets (RST, SYNC): the MCU pin's level, a floating pin read through the board's pull-down, goes to the chip pins.
 * CHIP OUT nets (INT): the chip's open-drain output pulls the MCU pin low; the board's pull-up makes a released line 1. */
#include "board.h"
#include "dev_l9966.h"
#include <string.h>

static const Vmcu_ChipBoard *s_cb;
static const SpiWire_Slave  *s_chip[VMCU_L9966_MAX];
static int32_t               s_value[255];          /* sensor values now */
static int8_t                s_int[VMCU_L9966_MAX]; /* INT level last shown on the pins */

static void apply_sensor(uint8_t i)
{
    const Vmcu_BoardSensor *s = &s_cb->sensors[i];
    if (s->kind == VMCU_SENSOR_SWITCH) {
        if (!s_value[i]) DevL9966_SetIo(s->chip, s->io, L9966_IO_OPEN, 0u);
        else if (s->arg) DevL9966_SetIo(s->chip, s->io, L9966_IO_VOLTAGE, 12000u);   /* closed to BAT */
        else DevL9966_SetIo(s->chip, s->io, L9966_IO_RESISTOR, 0u);                  /* closed to GND */
    }
}

void Board_Reset(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint8_t i;
    s_cb = b != NULL ? b->chips : NULL;
    memset(s_chip, 0, sizeof s_chip);
    if (s_cb == NULL) return;
    for (i = 0u; i < s_cb->l9966Count && i < VMCU_L9966_MAX; i++) {
        s_chip[i] = DevL9966_Init(i, s_cb->ctrlCfgHigh[i]);
        s_int[i] = 1;
    }
    for (i = 0u; i < s_cb->sensorCount; i++) {
        s_value[i] = s_cb->sensors[i].value;
        apply_sensor(i);
    }
    Board_PinsChanged();
}

void Board_PinsChanged(void)
{
    uint8_t n, i;
    if (s_cb == NULL) return;
    for (n = 0u; n < s_cb->netCount; n++) {
        const Vmcu_BoardNet *net = &s_cb->nets[n];
        int level;
        if (net->kind == VMCU_NET_L9966_INT) continue;
        level = Vmcu_PinState(net->pin);
        for (i = 0u; i < VMCU_L9966_MAX; i++) {
            if (!(net->chips & (1u << i)) || s_chip[i] == NULL) continue;
            if (net->kind == VMCU_NET_L9966_RST) DevL9966_SetRst(i, level);
            else DevL9966_SetSync(i, level);
        }
    }
}

int Board_PadLevel(uint16_t pin, int *level)
{
    uint8_t n, i;
    if (s_cb == NULL) return 0;
    for (n = 0u; n < s_cb->netCount; n++) {
        const Vmcu_BoardNet *net = &s_cb->nets[n];
        if (net->pin != pin) continue;
        if (net->kind != VMCU_NET_L9966_INT) {
            *level = 0;                              /* pull-down */
            return 1;
        }
        *level = 1;                                  /* pull-up, unless the chip pulls low */
        for (i = 0u; i < VMCU_L9966_MAX; i++)
            if ((net->chips & (1u << i)) && s_chip[i] != NULL && !DevL9966_Int(i)) *level = 0;
        return 1;
    }
    return 0;
}

uint64_t Board_NextEvent(void)
{
    uint64_t e = UINT64_MAX, x;
    uint8_t i;
    for (i = 0u; i < VMCU_L9966_MAX; i++) {
        if (s_chip[i] == NULL) continue;
        x = s_chip[i]->nextEvent(s_chip[i]->ctx);
        if (x < e) e = x;
    }
    return e;
}

void Board_ProcessEvent(uint64_t t)
{
    uint8_t i;
    int changed = 0;
    for (i = 0u; i < VMCU_L9966_MAX; i++) {
        if (s_chip[i] == NULL || s_chip[i]->nextEvent(s_chip[i]->ctx) > t) continue;
        s_chip[i]->processEvent(s_chip[i]->ctx, t);
        if (DevL9966_Int(i) != s_int[i]) {
            s_int[i] = (int8_t)DevL9966_Int(i);
            changed = 1;
        }
    }
    if (changed) Vmcu_PinsChanged();
}

const SpiWire_Slave *Board_Chip(uint8_t idx) { return idx < VMCU_L9966_MAX ? s_chip[idx] : NULL; }

int Board_SetSensor(const char *name, int32_t value)
{
    uint8_t i;
    if (s_cb == NULL || name == NULL) return 0;
    for (i = 0u; i < s_cb->sensorCount; i++) {
        if (strcmp(s_cb->sensors[i].name, name) != 0) continue;
        s_value[i] = value;
        apply_sensor(i);
        return 1;
    }
    return 0;
}

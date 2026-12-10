/* board.c - the chips beside the SPI bench: three L9966 wired to MCU pins by the nets of the bench's
 * Vmcu_ChipBoard (generated Bench_Cfg.c), and the sensors on their IO pins.
 * CHIP IN nets (RST, SYNC): the MCU pin's level, a floating pin read through the board's pull-down, goes to the chip pins.
 * CHIP OUT nets (INT): the chip's open-drain output pulls the MCU pin low; the board's pull-up makes a released line 1.
 * Sensors use the L9966 IO hooks: a switch is 12 V (to BAT) or 0 ohm (to GND) when closed and nothing when open, an NTC
 * a resistor to GND (R = r25 * exp(beta * (1/T - 1/298.15 K)), whole ohms), a pot a voltage source (its value in mV). */
#include "board.h"
#include "dev_l9966.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const Vmcu_ChipBoard *s_cb;
static const SpiWire_Slave  *s_chip[VMCU_L9966_MAX];
static int32_t               s_value[255];          /* sensor values now */
static int8_t                s_int[VMCU_L9966_MAX]; /* INT level last shown on the pins */
static uint8_t               s_onWire[VMCU_L9966_MAX];   /* the chip is on the SPI wire: the wire runs its events */
static int8_t                s_rst[VMCU_L9966_MAX], s_sync[VMCU_L9966_MAX];   /* levels the chip pins see */
static int8_t                s_shown[VMCU_L9966_MAX][4];   /* mode, RST, SYNC, INT last emitted; -1 = not yet */

static const char *const s_modeNames[] = { "WAKE", "RST_ACTIVE", "INIT", "NORMAL" };

static uint32_t ntc_ohm(const Vmcu_BoardSensor *s, int32_t celsius)
{
    double t = (double)celsius + 273.15;
    double r = (double)s->r25Ohm * exp((double)s->betaK * (1.0 / t - 1.0 / 298.15)) + 0.5;
    return r >= (double)UINT32_MAX ? UINT32_MAX : (uint32_t)r;
}

static int in_range(const Vmcu_BoardSensor *s, int32_t v)
{
    switch (s->kind) {
    case VMCU_SENSOR_SWITCH: return v == 0 || v == 1;
    case VMCU_SENSOR_NTC:    return v >= -40 && v <= 150;
    case VMCU_SENSOR_POT:    return v >= 0 && v <= 5000;
    default:                 return 0;
    }
}

static void sensor_range(const Vmcu_BoardSensor *s, int32_t *lo, int32_t *hi)
{
    *lo = s->kind == VMCU_SENSOR_NTC ? -40 : 0;
    *hi = s->kind == VMCU_SENSOR_NTC ? 150 : s->kind == VMCU_SENSOR_POT ? 5000 : 1;
}

static void emit_sensor(uint8_t i)
{
    Vmcu_Emitf("{\"type\":\"sensor\",\"t\":%llu,\"name\":\"%s\",\"value\":%ld}", (unsigned long long)Vmcu_Now(),
               s_cb->sensors[i].name, (long)s_value[i]);
}

static void apply_sensor(uint8_t i)
{
    const Vmcu_BoardSensor *s = &s_cb->sensors[i];
    if (s->kind == VMCU_SENSOR_SWITCH) {
        if (!s_value[i]) DevL9966_SetIo(s->chip, s->io, L9966_IO_OPEN, 0u);
        else if (s->arg) DevL9966_SetIo(s->chip, s->io, L9966_IO_VOLTAGE, 12000u);   /* closed to BAT */
        else DevL9966_SetIo(s->chip, s->io, L9966_IO_RESISTOR, 0u);                  /* closed to GND */
    } else if (s->kind == VMCU_SENSOR_NTC) {
        DevL9966_SetIo(s->chip, s->io, L9966_IO_RESISTOR, ntc_ohm(s, s_value[i]));
    } else if (s->kind == VMCU_SENSOR_POT) {
        DevL9966_SetIo(s->chip, s->io, L9966_IO_VOLTAGE, (uint32_t)s_value[i]);
    }
}

void Board_Reset(void)
{
    const Vmcu_SpiBench *b = Vmcu_GetSpiBench();
    uint8_t i, line;
    s_cb = b != NULL ? b->chips : NULL;
    memset(s_chip, 0, sizeof s_chip);
    memset(s_onWire, 0, sizeof s_onWire);
    memset(s_rst, 0, sizeof s_rst);
    memset(s_sync, 0, sizeof s_sync);
    memset(s_shown, -1, sizeof s_shown);
    if (s_cb == NULL) return;
    for (i = 0u; i < s_cb->l9966Count && i < VMCU_L9966_MAX; i++) {
        s_chip[i] = DevL9966_Init(i, s_cb->ctrlCfgHigh[i]);
        s_int[i] = 1;
        line = i < 2u ? s_cb->cs[1] : s_cb->cs[2];   /* chips 0 and 1 share the pair's line, chip 2 has its own */
        if (line != VMCU_CS_NONE) {
            SpiWire_Add(line, s_chip[i]);
            s_onWire[i] = 1u;
        }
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
            if (net->kind == VMCU_NET_L9966_RST) {
                DevL9966_SetRst(i, level);
                s_rst[i] = (int8_t)level;
            } else {
                DevL9966_SetSync(i, level);
                s_sync[i] = (int8_t)level;
            }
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
        if (s_chip[i] == NULL || s_onWire[i]) continue;   /* the wire schedules the chips on it */
        x = s_chip[i]->nextEvent(s_chip[i]->ctx);
        if (x < e) e = x;
    }
    return e;
}

void Board_ProcessEvent(uint64_t t)
{
    uint8_t i;
    int changed = 0;
    for (i = 0u; i < VMCU_L9966_MAX; i++) {          /* the events of the chips off the wire; the wire has run the others */
        if (s_chip[i] == NULL || s_onWire[i] || s_chip[i]->nextEvent(s_chip[i]->ctx) > t) continue;
        s_chip[i]->processEvent(s_chip[i]->ctx, t);
    }
    for (i = 0u; i < VMCU_L9966_MAX; i++) {          /* then every chip's INT against the level the pins last showed */
        if (s_chip[i] == NULL || DevL9966_Int(i) == s_int[i]) continue;
        s_int[i] = (int8_t)DevL9966_Int(i);
        changed = 1;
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
        if (!in_range(&s_cb->sensors[i], value)) return 0;
        s_value[i] = value;
        apply_sensor(i);
        if (Vmcu_EventsOn()) emit_sensor(i);
        return 1;
    }
    return 0;
}

int Board_SensorRange(const char *name, int32_t *lo, int32_t *hi)
{
    uint8_t i;
    if (s_cb == NULL || name == NULL) return 0;
    for (i = 0u; i < s_cb->sensorCount; i++) {
        if (strcmp(s_cb->sensors[i].name, name) != 0) continue;
        sensor_range(&s_cb->sensors[i], lo, hi);
        return 1;
    }
    return 0;
}

void Board_Emit(void)
{
    uint8_t i;
    if (s_cb == NULL || !Vmcu_EventsOn()) return;
    for (i = 0u; i < VMCU_L9966_MAX; i++) {
        int8_t now[4];
        uint8_t mode;
        if (s_chip[i] == NULL) continue;
        mode = DevL9966_Mode(i);
        now[0] = (int8_t)mode;
        now[1] = s_rst[i];
        now[2] = s_sync[i];
        now[3] = (int8_t)DevL9966_Int(i);
        if (memcmp(now, s_shown[i], sizeof now) == 0) continue;
        memcpy(s_shown[i], now, sizeof now);
        Vmcu_Emitf("{\"type\":\"chip\",\"t\":%llu,\"idx\":%u,\"mode\":\"%s\",\"rst\":%d,\"sync\":%d,\"int\":%d}",
                   (unsigned long long)Vmcu_Now(), (unsigned)i, mode < 4u ? s_modeNames[mode] : "?", now[1], now[2], now[3]);
    }
}

void Board_EmitInfo(void)
{
    static const char *const kinds[] = { "switch", "ntc", "pot" };
    static char buf[2048];
    size_t n = 0u;
    uint8_t i;
    if (s_cb == NULL || !Vmcu_EventsOn()) return;
    n += (size_t)snprintf(buf + n, sizeof buf - n, "{\"type\":\"chips\",\"chips\":[");
    for (i = 0u; i < s_cb->l9966Count && i < VMCU_L9966_MAX; i++)
        n += (size_t)snprintf(buf + n, sizeof buf - n, "%s{\"name\":\"L9966 %c\",\"addr\":\"%s\"}", i ? "," : "",
                              'A' + i, s_cb->ctrlCfgHigh[i] ? "11b" : "10b");
    n += (size_t)snprintf(buf + n, sizeof buf - n, "],\"sensors\":[");
    for (i = 0u; i < s_cb->sensorCount && n < sizeof buf; i++) {
        const Vmcu_BoardSensor *s = &s_cb->sensors[i];
        int32_t lo, hi;
        sensor_range(s, &lo, &hi);
        n += (size_t)snprintf(buf + n, sizeof buf - n, "%s{\"name\":\"%s\",\"chip\":%u,\"io\":%u,\"kind\":\"%s\",\"min\":%ld,\"max\":%ld",
                              i ? "," : "", s->name, s->chip, s->io, s->kind < 3u ? kinds[s->kind] : "?", (long)lo, (long)hi);
        if (n >= sizeof buf) break;
        if (s->kind == VMCU_SENSOR_SWITCH) n += (size_t)snprintf(buf + n, sizeof buf - n, ",\"to\":\"%s\"", s->arg ? "BAT" : "GND");
        else if (s->kind == VMCU_SENSOR_NTC) n += (size_t)snprintf(buf + n, sizeof buf - n, ",\"r25\":%lu,\"beta\":%u",
                                                                  (unsigned long)s->r25Ohm, s->betaK);
        if (n < sizeof buf) n += (size_t)snprintf(buf + n, sizeof buf - n, "}");
    }
    if (n < sizeof buf) (void)snprintf(buf + n, sizeof buf - n, "]}");
    Vmcu_Emitf("%s", buf);
    for (i = 0u; i < s_cb->sensorCount; i++) emit_sensor(i);
    Board_Emit();
}

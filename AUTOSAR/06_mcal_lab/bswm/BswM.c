/* BswM.c - the lab's basic software mode manager, reduced (integration lab, I6; see BswM.h). Provided. */
#include <stdio.h>
#include <string.h>
#include "BswM.h"
#include "EcuM.h"
#include "vmcu.h"

#define BSWM_MAX_PORTS  16u
#define BSWM_MAX_RULES  32u
#define BSWM_MAX_TIMERS 8u
#define BSWM_MAX_DEPTH  8u    /* expressions nest at most this deep; action lists call lists at most this deep */

static const BswM_ConfigType *s_cfg;
static BswM_ModeType s_mode[BSWM_MAX_PORTS];
static boolean       s_seen[BSWM_MAX_PORTS];     /* a request came since BswM_Init (the event shows the first one) */
static boolean       s_pending[BSWM_MAX_PORTS];  /* DEFERRED: arbitrate in the next BswM_MainFunction */
static uint8         s_rule[BSWM_MAX_RULES];     /* the last result, or BSWM_UNDEFINED */
static uint32        s_timerMs[BSWM_MAX_TIMERS];      /* 0: not running */
static uint64        s_timerStart[BSWM_MAX_TIMERS];   /* Vmcu_Now() at the start, ns */
static uint32        s_mainCalls;
static boolean       s_warnedUser, s_warnedMode, s_inArbitration;

static const char *const s_ecumStates[] = { "STARTUP", "RUN", "POST_RUN", "SHUTDOWN" };
static const char *const s_timerModes[] = { "STOPPED", "STARTED", "EXPIRED" };

static void mode_text(uint8 port, BswM_ModeType mode, char *buf, size_t size)
{
    uint8 src = s_cfg->Ports[port].Source;
    if (src == BSWM_SRC_ECUM_INDICATION && mode < 4u) snprintf(buf, size, "%s", s_ecumStates[mode]);
    else if (src == BSWM_SRC_TIMER && mode < 3u) snprintf(buf, size, "%s", s_timerModes[mode]);
    else snprintf(buf, size, "%u", (unsigned)mode);
}

/* ---------------------------------------------------------------- evaluation */
static boolean eval(BswM_ArgType a, uint8 depth)
{
    if (a.Kind == BSWM_ARG_CONDITION) {
        const BswM_ConditionType *c = &s_cfg->Conditions[a.Index];
        return (boolean)((s_mode[c->Port] == c->Value) == (c->Equals != FALSE));
    } else {
        const BswM_ExpressionType *e = &s_cfg->Expressions[a.Index];
        uint8 i, n = 0u;
        boolean all = TRUE, any = FALSE;
        if (depth >= BSWM_MAX_DEPTH) return FALSE;   /* the generator refuses cycles; this only keeps a bad table finite */
        for (i = 0u; i < e->ArgCount; i++) {
            boolean v = eval(e->Args[i], (uint8)(depth + 1u));
            all = (boolean)(all && v); any = (boolean)(any || v); if (v) n++;
        }
        switch (e->Operator) {
            case BSWM_AND:  return all;
            case BSWM_OR:   return any;
            case BSWM_NAND: return (boolean)!all;
            default:        return (boolean)((n & 1u) != 0u);   /* XOR: an odd number of TRUE arguments */
        }
    }
}

/* every port the expression uses has a mode: until then the rule is not arbitrated (its result stays as it is) */
static boolean defined(BswM_ArgType a, uint8 depth)
{
    if (a.Kind == BSWM_ARG_CONDITION) return (boolean)(s_mode[s_cfg->Conditions[a.Index].Port] != BSWM_MODE_UNDEFINED);
    if (depth < BSWM_MAX_DEPTH) {
        const BswM_ExpressionType *e = &s_cfg->Expressions[a.Index];
        uint8 i;
        for (i = 0u; i < e->ArgCount; i++) if (!defined(e->Args[i], (uint8)(depth + 1u))) return FALSE;
    }
    return TRUE;
}

static boolean uses_port(BswM_ArgType a, uint8 port, uint8 depth)
{
    if (a.Kind == BSWM_ARG_CONDITION) return (boolean)(s_cfg->Conditions[a.Index].Port == port);
    if (depth < BSWM_MAX_DEPTH) {
        const BswM_ExpressionType *e = &s_cfg->Expressions[a.Index];
        uint8 i;
        for (i = 0u; i < e->ArgCount; i++) if (uses_port(e->Args[i], port, (uint8)(depth + 1u))) return TRUE;
    }
    return FALSE;
}

/* ---------------------------------------------------------------- actions */
static void set_mode(uint8 port, BswM_ModeType mode);

static void timer_mode(uint8 timer, BswM_ModeType mode)
{
    uint8 p;
    for (p = 0u; p < s_cfg->PortCount; p++) {
        if (s_cfg->Ports[p].Source == BSWM_SRC_TIMER && s_cfg->Ports[p].Timer == timer) { set_mode(p, mode); s_pending[p] = TRUE; }
    }
}

static Std_ReturnType run_action(uint8 a)
{
    const BswM_ActionType *x = &s_cfg->Actions[a];
    Std_ReturnType r = E_OK;
    switch (x->Kind) {
        case BSWM_ACTION_USER_CALLOUT: r = x->Callout(); break;
        case BSWM_ACTION_TIMER_START:
            s_timerMs[x->Timer] = x->TimerMs ? x->TimerMs : 1u;
            s_timerStart[x->Timer] = Vmcu_Now();
            timer_mode(x->Timer, BSWM_TIMER_STARTED);
            break;
        case BSWM_ACTION_TIMER_STOP:
            s_timerMs[x->Timer] = 0u;
            timer_mode(x->Timer, BSWM_TIMER_STOPPED);
            break;
        default:
            Vmcu_Emitf("{\"type\":\"bswm\",\"t\":%llu,\"ev\":\"action\",\"action\":\"%s\",\"ok\":1}", (unsigned long long)Vmcu_Now(), x->Name);
            EcuM_GoDownHaltPoll(0u);   /* the event first: on a real ECU this call does not return */
            return E_OK;
    }
    Vmcu_Emitf("{\"type\":\"bswm\",\"t\":%llu,\"ev\":\"action\",\"action\":\"%s\",\"ok\":%d}", (unsigned long long)Vmcu_Now(), x->Name,
               r == E_OK ? 1 : 0);
    return r;
}

static void run_list(uint8 l, uint8 depth)
{
    const BswM_ActionListType *list = &s_cfg->Lists[l];
    uint8 i;
    Vmcu_Emitf("{\"type\":\"bswm\",\"t\":%llu,\"ev\":\"list\",\"list\":\"%s\"}", (unsigned long long)Vmcu_Now(), list->Name);
    for (i = 0u; i < list->ItemCount; i++) {
        const BswM_ItemType *it = &list->Items[i];
        Std_ReturnType r = E_OK;
        if (it->Kind == BSWM_ITEM_LIST) { if (depth < BSWM_MAX_DEPTH) run_list(it->Index, (uint8)(depth + 1u)); }
        else r = run_action(it->Index);
        if (r != E_OK && it->AbortOnFail) {
            Vmcu_Emitf("{\"type\":\"bswm\",\"t\":%llu,\"ev\":\"abort\",\"list\":\"%s\",\"action\":\"%s\"}", (unsigned long long)Vmcu_Now(),
                       list->Name, s_cfg->Actions[it->Index].Name);
            return;
        }
    }
}

/* ---------------------------------------------------------------- arbitration */
static void arbitrate(uint8 port)
{
    uint8 r;
    for (r = 0u; r < s_cfg->RuleCount; r++) {
        const BswM_RuleType *rule = &s_cfg->Rules[r];
        uint8 res, prev, list;
        if (!uses_port(rule->Expression, port, 0u) || !defined(rule->Expression, 0u)) continue;
        res = eval(rule->Expression, 0u) ? BSWM_TRUE : BSWM_FALSE;
        prev = s_rule[r];
        s_rule[r] = res;
        if (res != prev)
            Vmcu_Emitf("{\"type\":\"bswm\",\"t\":%llu,\"ev\":\"rule\",\"rule\":\"%s\",\"result\":\"%s\"}", (unsigned long long)Vmcu_Now(),
                       rule->Name, res == BSWM_TRUE ? "TRUE" : "FALSE");
        list = res == BSWM_TRUE ? rule->TrueList : rule->FalseList;
        if (list != BSWM_NO_LIST && (!s_cfg->Lists[list].Trigger || res != prev)) run_list(list, 0u);
    }
}

static void set_mode(uint8 port, BswM_ModeType mode)
{
    if (s_mode[port] != mode || !s_seen[port]) {
        char text[16];
        mode_text(port, mode, text, sizeof text);
        Vmcu_Emitf("{\"type\":\"bswm\",\"t\":%llu,\"ev\":\"mode\",\"port\":\"%s\",\"mode\":%u,\"text\":\"%s\"}", (unsigned long long)Vmcu_Now(),
                   s_cfg->Ports[port].Name, (unsigned)mode, text);
    }
    s_mode[port] = mode;
    s_seen[port] = TRUE;
}

static void request(uint8 port, BswM_ModeType mode)
{
    set_mode(port, mode);
    if (s_cfg->Ports[port].Processing == BSWM_DEFERRED || s_inArbitration) { s_pending[port] = TRUE; return; }
    s_inArbitration = TRUE;   /* a request from inside an action list waits for the next BswM_MainFunction */
    arbitrate(port);
    s_inArbitration = FALSE;
}

/* ---------------------------------------------------------------- API */
void BswM_Init(const BswM_ConfigType *ConfigPtr)
{
    char buf[1024];
    size_t n = 0u;
    uint8 i;
    s_cfg = ConfigPtr;
    s_mainCalls = 0u;
    s_warnedUser = s_warnedMode = s_inArbitration = FALSE;
    memset(s_seen, 0, sizeof s_seen);
    memset(s_pending, 0, sizeof s_pending);
    memset(s_timerMs, 0, sizeof s_timerMs);
    if (s_cfg == NULL_PTR) return;
    for (i = 0u; i < s_cfg->PortCount && i < BSWM_MAX_PORTS; i++) s_mode[i] = s_cfg->Ports[i].InitMode;
    for (i = 0u; i < s_cfg->RuleCount && i < BSWM_MAX_RULES; i++) s_rule[i] = s_cfg->Rules[i].InitState;
    buf[0] = '\0';
    for (i = 0u; i < s_cfg->PortCount && n < sizeof buf; i++) {
        int k = snprintf(buf + n, sizeof buf - n, "%s\"%s\"", i ? "," : "", s_cfg->Ports[i].Name);
        if (k < 0) break;
        n += (size_t)k;
    }
    Vmcu_Emitf("{\"type\":\"bswmMeta\",\"t\":%llu,\"configured\":%d,\"mainPeriodMs\":%lu,\"ports\":[%s],\"rules\":%u}",
               (unsigned long long)Vmcu_Now(), s_cfg->Configured ? 1 : 0, (unsigned long)s_cfg->MainPeriodMs, buf, (unsigned)s_cfg->RuleCount);
}

void BswM_Deinit(void) { s_cfg = NULL_PTR; }

void BswM_RequestMode(BswM_UserType RequesterId, BswM_ModeType RequestedMode)
{
    uint8 p;
    if (s_cfg == NULL_PTR || !s_cfg->Configured) return;
    for (p = 0u; p < s_cfg->PortCount; p++) {
        const BswM_PortType *port = &s_cfg->Ports[p];
        if (port->Source != BSWM_SRC_GENERIC_REQUEST || port->RequesterId != RequesterId) continue;
        if (RequestedMode > port->MaxMode) {
            if (!s_warnedMode) Vmcu_Warn("BswM_RequestMode: requester %u asks for mode %u, above BswMRequestedModeMax %u of %s "
                                         "(BSWM_E_REQ_MODE_OUT_OF_RANGE): ignored", (unsigned)RequesterId, (unsigned)RequestedMode,
                                         (unsigned)port->MaxMode, port->Name);
            s_warnedMode = TRUE;
            return;
        }
        request(p, RequestedMode);
        return;
    }
    if (!s_warnedUser) Vmcu_Warn("BswM_RequestMode: no BswMGenericRequest has BswMModeRequesterId %u (BSWM_E_REQ_USER_OUT_OF_RANGE): "
                                 "the request is dropped", (unsigned)RequesterId);
    s_warnedUser = TRUE;
}

void BswM_EcuM_CurrentState(uint8 CurrentState)
{
    uint8 p;
    if (s_cfg == NULL_PTR || !s_cfg->Configured) return;
    for (p = 0u; p < s_cfg->PortCount; p++) if (s_cfg->Ports[p].Source == BSWM_SRC_ECUM_INDICATION) request(p, CurrentState);
}

void BswM_MainFunction(void)
{
    uint8 i;
    if (s_cfg == NULL_PTR || !s_cfg->Configured) return;
    if (s_mainCalls++ == 0u) Vmcu_Emitf("{\"type\":\"bswm\",\"t\":%llu,\"ev\":\"main\"}", (unsigned long long)Vmcu_Now());
    /* A timer expires in the first call at which its time has passed, to within half a period: the resolution is the period. (A real
     * BswM counts its calls; counting time instead, a timer started just before this call in the same job is not one period short.) */
    for (i = 0u; i < s_cfg->TimerCount && i < BSWM_MAX_TIMERS; i++) {
        if (s_timerMs[i] == 0u) continue;
        if ((Vmcu_Now() - s_timerStart[i]) + (uint64)s_cfg->MainPeriodMs * 500000u >= (uint64)s_timerMs[i] * 1000000u) {
            s_timerMs[i] = 0u;
            timer_mode(i, BSWM_TIMER_EXPIRED);
        }
    }
    s_inArbitration = TRUE;
    for (i = 0u; i < s_cfg->PortCount; i++) {
        if (!s_pending[i]) continue;
        s_pending[i] = FALSE;
        arbitrate(i);
    }
    s_inArbitration = FALSE;
}

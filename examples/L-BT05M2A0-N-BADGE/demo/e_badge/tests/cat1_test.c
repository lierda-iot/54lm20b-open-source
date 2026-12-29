#include "cat1_at.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void expect(struct cat1_at *at, int64_t ms, bool stop, const char *cmd)
{
    const char *tx = cat1_at_next(at, ms, stop);
    if (cmd ? !tx || strcmp(tx, cmd) : tx != NULL) {
        fprintf(stderr, "t=%ld expected %s got %s\n", (long)ms,
                cmd ? cmd : "-", tx ? tx : "-");
        assert(0);
    }
}

/* t=0 is UART ready, 2 seconds after EN. */
static void reset_modem(struct cat1_at *at)
{
    cat1_at_init(at, 0);
    assert(cat1_at_baud(at) == 115200 && at->csq == -1 && at->registration == -1);
    expect(at, 1299, false, NULL);
    expect(at, 1300, false, "+++");
    cat1_at_line(at, 1320, "OK");
    cat1_at_line(at, 1350, "RDY");
    expect(at, 1499, false, NULL);
    expect(at, 1500, false, "AT+ECRST");
    cat1_at_line(at, 1510, "OK");
    assert(!at->waiting && !at->ready);
}

static void boot(struct cat1_at *at)
{
    reset_modem(at);
    cat1_at_line(at, 1600, "RDY");
    expect(at, 3499, false, NULL);
    expect(at, 3500, false, "AT");
}

static void register_modem(struct cat1_at *at, int t)
{
    cat1_at_line(at, ++t, "OK");
    expect(at, t, false, "ATE0");
    cat1_at_line(at, ++t, "OK");
    expect(at, t, false, "AT+CMEE=1");
    cat1_at_line(at, ++t, "OK");
    expect(at, t, false, "AT+QSIMDET?");
    cat1_at_line(at, ++t, "ERROR");
    expect(at, t, false, "AT%SIMCFG?");
    cat1_at_line(at, ++t, "ERROR");
    expect(at, t, false, "AT+ECSIMCFG?");
    cat1_at_line(at, ++t, "ERROR");
    expect(at, t, false, "AT+CPIN?");
    cat1_at_line(at, ++t, "+CPIN: READY");
    cat1_at_line(at, ++t, "OK");
    expect(at, t, false, "AT+CEREG?");
    cat1_at_line(at, ++t, "+CEREG: 0,1");
    cat1_at_line(at, ++t, "OK");
    expect(at, t, false, "AT+CSQ");
    cat1_at_line(at, ++t, "+CSQ: 23,99");
    cat1_at_line(at, ++t, "OK");
    assert(at->online && at->signal == CAT1_FOUR && at->csq == 23 && !at->failures);
    expect(at, t + 1999, false, NULL);
    expect(at, t + 2000, false, "AT+CPIN?");
}

static void handshake(void)
{
    struct cat1_at at;
    boot(&at);
    register_modem(&at, 3500);

    reset_modem(&at);
    expect(&at, 4999, false, NULL);
    expect(&at, 5000, false, "AT"); /* No RDY is not fatal. */
    register_modem(&at, 5000);

    reset_modem(&at);
    expect(&at, 3500, false, NULL);
    cat1_at_line(&at, 4200, "RDY");
    expect(&at, 4200, false, "AT");
    cat1_at_line(&at, 4210, "OK");
    expect(&at, 4210, false, "ATE0");
    cat1_at_line(&at, 4220, "ERROR");
    expect(&at, 5319, false, NULL);
    expect(&at, 5320, false, "+++");
    cat1_at_line(&at, 5340, "OK");
    expect(&at, 5520, false, "AT");
    register_modem(&at, 5520);
}

static void retry(struct cat1_at *at)
{
    boot(at);
    expect(at, 5500, false, NULL);
    expect(at, 6599, false, NULL);
    expect(at, 6600, false, "+++");
    expect(at, 6799, false, NULL);
    expect(at, 6800, false, "AT");
    assert(at->signal == CAT1_SEARCH);
}

static void baud_scan(int success)
{
    const unsigned rates[] = {921600, 460800, 230400, 57600, 9600};
    struct cat1_at at;
    retry(&at);
    int t = 8800;
    for (int i = 0; i < 5; ++i, t += 1000) {
        expect(&at, t, false, NULL);
        assert(cat1_at_baud(&at) == rates[i]);
        cat1_at_line(&at, t + 50, "OK"); /* stale */
        expect(&at, t + 199, false, NULL);
        expect(&at, t + 200, false, "AT");
        if (i == success) {
            cat1_at_line(&at, t + 250, "OK");
            expect(&at, t + 250, false, "AT"); /* verify again */
            register_modem(&at, t + 250);
            assert(cat1_at_baud(&at) == rates[i]);
            return;
        }
        expect(&at, t + 999, false, NULL);
    }
    expect(&at, t, false, NULL);
    assert(cat1_at_baud(&at) == 115200 && at.signal == CAT1_ERROR);
    expect(&at, t + 200, false, "AT+QPOWD=1");
    expect(&at, t + 65199, false, NULL);
    assert(!at.done);
    expect(&at, t + 65200, false, NULL);
    assert(at.done && !at.confirmed);
}

static void errors_and_shutdown(void)
{
    struct cat1_at at;
    retry(&at);
    cat1_at_line(&at, 6850, "ERROR");
    expect(&at, 7050, false, "AT+QPOWD=1");
    assert(cat1_at_baud(&at) == 115200 && at.signal == CAT1_ERROR);

    cat1_at_init(&at, 0);
    expect(&at, 1300, false, "+++");
    expect(&at, 1400, true, NULL);
    expect(&at, 1500, true, "AT+QPOWD=1");
    cat1_at_line(&at, 1600, "POWERED DOWN");
    assert(at.done && at.confirmed);

    reset_modem(&at);
    expect(&at, 1600, true, NULL);
    expect(&at, 5000, true, "AT+QPOWD=1");
}

static void reinitialize_slot(void)
{
    struct cat1_at at;
    boot(&at);
    register_modem(&at, 3500);
    int t = 6050;
    cat1_at_line(&at, t, "RDY");
    assert(!at.online && at.signal == CAT1_SEARCH);
    expect(&at, t + 200, false, "ATE0");
    cat1_at_line(&at, t + 210, "OK");
    expect(&at, t + 210, false, "AT+CMEE=1");
    cat1_at_line(&at, t + 220, "ERROR");
    expect(&at, t + 220, false, "AT+QSIMDET?");
    cat1_at_line(&at, t + 221, "+QSIMDET: 1,1");
    cat1_at_line(&at, t + 222, "OK");
    expect(&at, t + 222, false, "AT%SIMCFG?");
    cat1_at_line(&at, t + 230, "%SIMCFG: \"SimPresenceDetect\",1");
    cat1_at_line(&at, t + 231, "%SIMCFG: \"SimPreDetectPeriod\",2");
    cat1_at_line(&at, t + 232, "OK");
    t += 232;
    for (int i = 0; i < 8; ++i) {
        expect(&at, t, false, "AT+CPIN?");
        cat1_at_line(&at, ++t, "ERROR");
        t += 2000;
    }
    expect(&at, t, false, "AT+CPIN?");
    cat1_at_line(&at, ++t, "+CPIN: READY");
    cat1_at_line(&at, ++t, "OK");
    expect(&at, t, false, "AT+CEREG?");
    cat1_at_line(&at, ++t, "+CME ERROR: 10");
    assert(at.signal == CAT1_NO_SIM);
    t += 2000;
    expect(&at, t, false, "AT+QSIMSTAT?");
    cat1_at_line(&at, ++t, "ERROR");
    assert(!at.slot_status);
    for (int i = 0; i < 5; ++i) {
        if (i) t += 2000;
        expect(&at, t, false, "AT+CPIN?");
        t += 2000;
        expect(&at, t, false, i == 4 ? "AT+QPOWD=1" : NULL);
    }
}

static void slot_changes(void)
{
    struct cat1_at at;
    boot(&at);
    cat1_at_line(&at, 3510, "OK");
    expect(&at, 3510, false, "ATE0");
    cat1_at_line(&at, 3520, "OK");
    expect(&at, 3520, false, "AT+CMEE=1");
    cat1_at_line(&at, 3530, "OK");
    expect(&at, 3530, false, "AT+QSIMDET?");
    cat1_at_line(&at, 3531, "ERROR");
    expect(&at, 3531, false, "AT%SIMCFG?");
    cat1_at_line(&at, 3540, "%SIMCFG: \"SimPresenceDetect\",0");
    cat1_at_line(&at, 3541, "%SIMCFG: \"SimPreDetectPeriod\",29");
    cat1_at_line(&at, 3542, "OK");
    expect(&at, 3542, false, "AT%SIMCFG=\"SimPresenceDetect\",1");
    cat1_at_line(&at, 3550, "OK");
    expect(&at, 3550, false, "AT%SIMCFG=\"SimPreDetectPeriod\",2");
    cat1_at_line(&at, 3560, "OK");
    expect(&at, 3560, false, "AT%SIMCFG?");
    cat1_at_line(&at, 3561, "%SIMCFG: \"SimPresenceDetect\",1");
    cat1_at_line(&at, 3562, "%SIMCFG: \"SimPreDetectPeriod\",2");
    cat1_at_line(&at, 3563, "OK");
    int t = 3563;
    for (int i = 0; i < 320; ++i) {
        expect(&at, t, false, "AT+CPIN?");
        cat1_at_line(&at, ++t, "+CME ERROR: 10");
        assert(at.signal == CAT1_NO_SIM && !at.online && !at.failures);
        expect(&at, t + 1999, false, NULL);
        t += 2000;
    }
    expect(&at, t, false, "AT+CPIN?");
    cat1_at_line(&at, ++t, "+CPIN: \"SIM PIN\"");
    assert(at.signal == CAT1_PIN);
    cat1_at_line(&at, ++t, "OK");
    cat1_at_line(&at, ++t, "+CPIN: READY");
    assert(at.signal == CAT1_SEARCH);
    t += 200;
    expect(&at, t, false, "AT+CPIN?");
    cat1_at_line(&at, ++t, "+CPIN: \"READY\"");
    cat1_at_line(&at, ++t, "OK");
    expect(&at, t, false, "AT+CEREG?");
    cat1_at_line(&at, ++t, "+CEREG: 0,2");
    cat1_at_line(&at, ++t, "OK");
    assert(!at.online && at.signal == CAT1_SEARCH);
    for (int i = 0; i < 4; ++i) {
        t += 2000;
        expect(&at, t, false, "AT+CPIN?");
        cat1_at_line(&at, ++t, "+CPIN: READY");
        cat1_at_line(&at, ++t, "OK");
        if (i == 1) assert(at.signal == CAT1_FOUR);
        expect(&at, t, false, "AT+CEREG?");
        cat1_at_line(&at, ++t, "+CEREG: 0,5");
        cat1_at_line(&at, ++t, "OK");
        expect(&at, t, false, "AT+CSQ");
        cat1_at_line(&at, ++t, i ? "+CSQ: 3,99" : "+CSQ: 30,99");
        if (i == 2) cat1_at_line(&at, ++t, "+CPIN: NOT INSERTED");
        cat1_at_line(&at, ++t, "OK");
        if (i == 2) {
            assert(!at.online && at.signal == CAT1_NO_SIM);
            assert(at.registration == -1 && at.csq == -1);
            --t; /* Next poll is relative to removal, not the stale OK. */
        } else {
            assert(at.online && at.signal == (i ? CAT1_ONE : CAT1_FOUR));
        }
    }
    cat1_at_line(&at, ++t, "+CME ERROR: SIM not inserted");
    assert(at.signal == CAT1_NO_SIM && !at.online);
    expect(&at, ++t, true, "AT+QPOWD=1");
}

static void slot_enable_and_verify(bool persists)
{
    struct cat1_at at;
    boot(&at);
    int t = 3500;
    for (int pass = 0; pass < 2; ++pass) {
        cat1_at_line(&at, ++t, "OK");
        expect(&at, t, false, "ATE0");
        cat1_at_line(&at, ++t, "OK");
        expect(&at, t, false, "AT+CMEE=1");
        cat1_at_line(&at, ++t, "OK");
        expect(&at, t, false, "AT+QSIMDET?");
        cat1_at_line(&at, ++t, pass && persists ? "+QSIMDET: 1,1" : "+QSIMDET: 0, 0");
        cat1_at_line(&at, ++t, "OK");
        if (pass) break;
        expect(&at, t, false, "AT+QSIMDET=1,1");
        cat1_at_line(&at, ++t, "OK");
        t += 200;
        expect(&at, t, false, "AT+ECRST");
        assert(!at.ready);
        cat1_at_line(&at, t + 500, "RDY");
        t += 2000;
        expect(&at, t, false, "AT");
    }
    expect(&at, t, false, "AT%SIMCFG?");
    cat1_at_line(&at, ++t, "ERROR");
    expect(&at, t, false, "AT+ECSIMCFG?");
    cat1_at_line(&at, ++t, "+ECSIMCFG: \"SimSimulator\",0,\"SimPresenceDetect\",0,\"simPreDetectPeriod\",29,\"SoftSim\",0");
    cat1_at_line(&at, ++t, "OK");
    expect(&at, t, false, "AT+ECSIMCFG=\"SimPresenceDetect\",1");
    cat1_at_line(&at, ++t, "OK");
    expect(&at, t, false, "AT+ECSIMCFG=\"simPreDetectPeriod\",2");
    cat1_at_line(&at, ++t, "OK");
    expect(&at, t, false, "AT+ECSIMCFG?");
    cat1_at_line(&at, ++t, "+ECSIMCFG: \"SimPresenceDetect\",1,\"simPreDetectPeriod\",2");
    cat1_at_line(&at, ++t, "OK");
    assert(at.detect == 1 && at.period == 2);
    expect(&at, t, false, "AT+CPIN?");
    cat1_at_line(&at, ++t, "+CPIN: SIM REMOVED");
    assert(at.signal == CAT1_NO_SIM);
    t += 2000;
    expect(&at, t, false, "AT+QSIMSTAT?");
    cat1_at_line(&at, ++t, "+QSIMSTAT: 0,0");
    cat1_at_line(&at, ++t, "OK");
    expect(&at, t, false, "AT+CPIN?");
    cat1_at_line(&at, ++t, "+CME ERROR: 10");
    t += 2000;
    expect(&at, t, false, "AT+QSIMSTAT?");
    cat1_at_line(&at, ++t, "+QSIMSTAT: 0,1");
    cat1_at_line(&at, ++t, "OK");
    cat1_at_line(&at, ++t, "+CPIN: READY");
    t += 200;
    expect(&at, t, false, "AT+CPIN?");
    cat1_at_line(&at, ++t, "+CPIN: READY");
    cat1_at_line(&at, ++t, "OK");
    expect(&at, t, false, "AT+CEREG?");
    cat1_at_line(&at, ++t, "+CEREG: 0,1");
    cat1_at_line(&at, ++t, "OK");
    expect(&at, t, false, "AT+CSQ");
    cat1_at_line(&at, ++t, "+CSQ: 16,99");
    cat1_at_line(&at, ++t, "OK");
    assert(at.signal == CAT1_THREE && at.online);
}

static void unsupported_options(void)
{
    struct cat1_at at = {.cmd = SLOT_READ};
    expect(&at, 0, false, "AT+QSIMDET?");
    cat1_at_line(&at, 1, "+QSIMDET: 0,1,2");
    cat1_at_line(&at, 2, "OK");
    expect(&at, 2, false, "AT%SIMCFG?");
    cat1_at_line(&at, 3, "%SIMCFG: \"SimPresenceDetect\",0");
    cat1_at_line(&at, 4, "ERROR");
    expect(&at, 4, false, "AT+ECSIMCFG?");
    cat1_at_line(&at, 5, "+ECSIMCFG: \"SimPresenceDetect\",0");
    expect(&at, 2004, false, "AT+CPIN?");
    assert(!at.slot_attempted);
}

int main(void)
{
    handshake();
    for (int i = -1; i < 5; ++i) baud_scan(i);
    errors_and_shutdown();
    reinitialize_slot();
    slot_changes();
    slot_enable_and_verify(true);
    slot_enable_and_verify(false);
    unsupported_options();
    puts("CAT1 startup, recovery, baud scan, registration, shutdown and SIM hotplug tests passed");
    return 0;
}

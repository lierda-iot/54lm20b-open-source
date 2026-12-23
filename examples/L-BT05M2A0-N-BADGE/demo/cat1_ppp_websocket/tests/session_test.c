#include "session.h"
#include "badge_power.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

struct fake {
    char trace[32];
    unsigned count;
    int link_error, tcp_error, ws_error, send_result;
};
static void mark(struct fake *f, char c) { f->trace[f->count++] = c; }
static int link_open(void *p) { struct fake *f=p; mark(f,'L'); return f->link_error; }
static int tcp_open(void *p) { struct fake *f=p; mark(f,'T'); return f->tcp_error ? f->tcp_error : 0; }
static int ws_open(void *p, int tcp) { struct fake *f=p; assert(tcp==0); mark(f,'W'); return f->ws_error ? f->ws_error : 2; }
static int send_text(void *p, int ws, const char *s, size_t n) {
    struct fake *f=p;
    assert(ws==2 && n==5 && memcmp(s,"12345",5)==0);
    mark(f,'S'); return f->send_result;
}
static void ws_close(void *p, int ws, int tcp) { assert(ws==2 && tcp==0); mark(p,'w'); }
static void tcp_close(void *p, int tcp) { assert(tcp==0); mark(p,'t'); }
static void link_close(void *p) { mark(p,'l'); }
static int power_enable(void *p) { struct fake *f=p; mark(f,'P'); return f->link_error; }
static void power_wait(void *p, unsigned ms) { assert(ms==2000); mark(p,'D'); }

static int probe_baud(void *p, unsigned rate)
{
    struct fake *f = p;
    assert(rate != 1000000);
    mark(f, rate == 115200 ? 'A' : 'B');
    return rate == 115200 ? f->link_error : f->tcp_error;
}
static int start_monitor(void *p) { mark(p,'M'); return 0; }
static int failed_handoff(void *p) { mark(p,'M'); return -EBUSY; }
static const struct session_ops ops={link_open,tcp_open,ws_open,send_text,ws_close,tcp_close,link_close,NULL};

int main(void)
{
    struct fake f={.send_result=5};
    assert(session_run(&ops,&f,"12345")==0);
    assert(strcmp(f.trace,"LTWSwtl")==0);
    puts("PASS: 单次发送与逆序释放，包含合法描述符0");
    struct session_ops badge=ops;
    badge.start_monitor=start_monitor;
    f=(struct fake){.send_result=5};
    assert(session_run(&badge,&f,"12345")==0 && strcmp(f.trace,"LTWSwtM")==0);
    f=(struct fake){.send_result=2};
    assert(session_run(&badge,&f,"12345")==-EIO && strcmp(f.trace,"LTWSwtl")==0);
    f=(struct fake){.ws_error=-EPROTO};
    assert(session_run(&badge,&f,"12345")==-EPROTO && strcmp(f.trace,"LTWtl")==0);
    badge.start_monitor=failed_handoff;
    f=(struct fake){.send_result=5};
    assert(session_run(&badge,&f,"12345")==-EBUSY && strcmp(f.trace,"LTWSwtMl")==0);
    puts("PASS: 仅完整发送且串口交接成功后保留驻网，失败按原顺序释放");
    f=(struct fake){.send_result=2};
    assert(session_run(&ops,&f,"12345")==-EIO);
    assert(strcmp(f.trace,"LTWSwtl")==0);
    puts("PASS: 部分发送失败，不重复发帧且完整清理");
    f=(struct fake){.link_error=-ETIMEDOUT};
    assert(session_run(&ops,&f,"12345")==-ETIMEDOUT && strcmp(f.trace,"Ll")==0);
    f=(struct fake){.tcp_error=-ECONNREFUSED};
    assert(session_run(&ops,&f,"12345")==-ECONNREFUSED && strcmp(f.trace,"LTl")==0);
    f=(struct fake){.ws_error=-EPROTO};
    assert(session_run(&ops,&f,"12345")==-EPROTO && strcmp(f.trace,"LTWtl")==0);
    f=(struct fake){.send_result=-ENOTCONN};
    assert(session_run(&ops,&f,"12345")==-ENOTCONN && strcmp(f.trace,"LTWSwtl")==0);
    puts("PASS: PPP超时、TCP拒绝、握手失败、发送时掉线均保留首个错误并清理");
    f=(struct fake){0};
    assert(session_run(&ops,&f,"")==-EINVAL && f.count==0);
    assert(session_run(NULL,&f,"12345")==-EINVAL && f.count==0);
    assert(session_uart_handoff_result(0,false)==-ETIMEDOUT);
    assert(session_uart_handoff_result(0,true)==0);
    assert(session_uart_handoff_result(-EFAULT,false)==0);
    assert(session_uart_handoff_result(-EIO,true)==-EIO);
    puts("PASS: AT接收未确认停止时禁止PPP接管，已停止和驱动错误分别处理");
    assert(session_validate("example.com",8081,"/ws","12345","")==0);
    assert(session_validate("bad\r\nhost",8081,"/ws","12345","")==-EINVAL);
    assert(session_validate("example.com",0,"/ws","12345","")==-EINVAL);
    assert(session_validate("example.com",65536,"/ws","12345","")==-EINVAL);
    assert(session_validate("example.com",8081,"ws","12345","")==-EINVAL);
    char boundary[258]; memset(boundary,'a',sizeof(boundary));
    boundary[255]=0;
    assert(session_validate("example.com",8081,"/ws",boundary,"")==0);
    boundary[255]='a'; boundary[256]=0;
    assert(session_validate("example.com",8081,"/ws",boundary,"")==0);
    boundary[256]='a'; boundary[257]=0;
    assert(session_validate("example.com",8081,"/ws",boundary,"")==-EMSGSIZE);
    assert(session_validate("example.com",8081,"/ws","12345","Authorization: x")==-EINVAL);
    puts("PASS: 配置拒绝非法主机/端口/路径/头与文本255/256/257字节边界");
    const struct session_power_ops power_ops={power_enable,power_wait};
    f=(struct fake){0};
    assert(session_power_start(&power_ops,&f,2000)==0 && strcmp(f.trace,"PD")==0);
    f=(struct fake){.link_error=-ENODEV};
    assert(session_power_start(&power_ops,&f,2000)==-ENODEV && strcmp(f.trace,"P")==0);
    puts("PASS: 蜂窝EN成功才等待稳定，使能失败立即返回");
    const unsigned rates[] = {1000000, 115200, 460800, 921600};
    f = (struct fake){.link_error=-ETIMEDOUT};
    assert(session_probe_baud(probe_baud,&f,1000000,rates,4)==0);
    assert(strcmp(f.trace,"AB")==0);
    f = (struct fake){.link_error=-EBUSY};
    assert(session_probe_baud(probe_baud,&f,1000000,rates,4)==-EBUSY);
    assert(strcmp(f.trace,"A")==0);
    f = (struct fake){.link_error=-ETIMEDOUT,.tcp_error=-ETIMEDOUT};
    assert(session_probe_baud(probe_baud,&f,1000000,rates,4)==-ETIMEDOUT);
    assert(strcmp(f.trace,"ABB")==0);
    puts("PASS: AT试速跳过已试速率，收到应答即停止，串口错误不继续");
    assert(session_cereg_status("\r\n+CEREG: 0,128\r\n\r\nOK\r\n")==128);
    assert(!session_cell_registered(session_cereg_status("\r\n+CEREG: 0,128\r\nOK\r\n")));
    assert(session_cell_registered(session_cereg_status("\r\n+CEREG: 0,1\r\nOK\r\n")));
    assert(session_cell_registered(session_cereg_status("\r\n+CEREG: 2, 5,\"1234\"\r\nOK\r\n")));
    assert(!session_cell_registered(session_cereg_status("\r\n+CEREG: 0,15\r\nOK\r\n")));
    assert(!session_cell_registered(session_cereg_status("\r\n+CEREG: 0,1x\r\nOK\r\n")));
    assert(!session_cell_registered(session_cereg_status("\r\n+CEREG: 1\r\nOK\r\n")));
    puts("PASS: 实板CEREG 128不算注册，只接受完整的状态1和5");
    assert(session_at_has_cme_error("\r\n+CME ERROR: 10\r\n"));
    assert(!session_at_has_cme_error("\r\n+CME ERROR: 10\r"));
    assert(session_sim_status("\r\n+CME ERROR: 10\r\n")==-ENODEV);
    assert(session_sim_status("\r\n+CME ERROR: 100\r\n")==-EIO);
    assert(session_sim_status("\r\n+CPIN: SIM PIN\r\n\r\nOK\r\n")==-EACCES);
    assert(session_sim_status("\r\n+CPIN: READY\r\n\r\nOK\r\n")==0);
    assert(session_sim_status("\r\n+CPIN: READYX\r\n\r\nOK\r\n")==-EIO);
    puts("PASS: CPIN精确识别SIM缺失、锁定、可用及截断应答");
    char id[21];
    assert(session_iccid("\r\n+ECICCID: 00123456789012345678\r\n\r\nOK\r\n",id,sizeof(id))==0);
    assert(strcmp(id,"00123456789012345678")==0);
    assert(session_iccid("+ECICCID: \"0012345678901234567\"\r\nOK\r\n",id,sizeof(id))==0);
    assert(strcmp(id,"0012345678901234567")==0);
    assert(session_iccid("+ECICCID: 12345\r\nOK\r\n",id,sizeof(id))==-EPROTO && !id[0]);
    assert(session_iccid("+ECICCID: 123456789012345678901\r\nOK\r\n",id,sizeof(id))==-EPROTO);
    assert(session_iccid("+ECICCID: 12345678901234567890\r\n",id,sizeof(id))==-EPROTO);
    assert(session_iccid("+ECICCID: 12345678901234567890\r\nOK\r\n",id,20)==-ENOSPC);
    puts("PASS: ICCID 保留前导零，检查引号、长度、终止符和输出空间");
    char quality[64];
    assert(session_csq("+CSQ: 22,0\r\nOK\r\n",quality,sizeof(quality))==0);
    assert(strcmp(quality,"CSQ=22 RSSI=-69dBm BER=0")==0);
    assert(session_csq("+CSQ: 0, 7\r\nOK\r\n",quality,sizeof(quality))==0);
    assert(strstr(quality,"RSSI<=-113dBm"));
    assert(session_csq("+CSQ: 31,99\r\nOK\r\n",quality,sizeof(quality))==0);
    assert(strstr(quality,"RSSI>=-51dBm"));
    assert(session_csq("+CSQ: 99,99\r\nOK\r\n",quality,sizeof(quality))==0);
    assert(strstr(quality,"RSSI=unknown"));
    assert(session_csq("+CSQ: 32,1\r\nOK\r\n",quality,sizeof(quality))==-EPROTO && !quality[0]);
    assert(session_csq("+CSQ: 1,8\r\nOK\r\n",quality,sizeof(quality))==-EPROTO);
    assert(session_csq("+CSQ: 1,3,4\r\nOK\r\n",quality,sizeof(quality))==-EPROTO);
    assert(session_csq("+CSQ: 1,3\r\nERROR\r\n",quality,sizeof(quality))==-EPROTO);
    assert(session_csq("+CSQ: 1,3\r\n+CSQ: 2,4\r\nOK\r\n",quality,sizeof(quality))==-EPROTO);
    puts("PASS: CSQ 强度换算、上下界、未知值和无效响应不沿用旧值");
    assert(badge_power_guard(0,599999,600000,false)==0);
    assert(badge_power_guard(0,600000,600000,false)==-ETIME);
    assert(badge_power_guard(0,600001,600000,false)==-ETIME);
    assert(badge_power_guard(0,600001,600000,true)==0);
    assert(badge_power_guard(-ERANGE,600001,600000,false)==-ERANGE);
    assert(badge_power_guard(-ERANGE,600001,600000,true)==-ERANGE);
    puts("PASS: 仅监测阶段跳过供电时限，电源故障始终优先");
    return 0;
}

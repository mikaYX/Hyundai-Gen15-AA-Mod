#include <assert.h>
#include <stdio.h>
#include "../../radio/service/carlink_usb.h"

typedef struct {
    uint8_t refuse;
    uintptr_t closed[2];
    unsigned opens, closes;
} Port;

static int open_pipe(void *context, uint8_t address, uintptr_t *pipe)
{
    Port *port = context;
    ++port->opens;
    if (address == port->refuse)
        return 0;
    *pipe = (uintptr_t)address;
    return 1;
}

static void close_pipe(void *context, uintptr_t pipe)
{
    Port *port = context;
    assert(port->closes < 2);
    port->closed[port->closes++] = pipe;
}

int main(void)
{
    uint8_t device[] = {18,1,0,2,0,0,0,64,0x14,0x13,0x21,0x15,9,4,3,4,5,1};
    uint8_t config[] = {
        9,2,32,0,1,1,0,0xc0,0,
        9,4,0,0,2,0xff,0xf0,0,0,
        7,5,0x81,2,0,2,0,
        7,5,0x01,2,0,2,0
    };
    CarlinkEndpoints endpoints;
    CarlinkPipes pipes = {0, 0};
    Port port = {0};
    const CarlinkPipeOps ops = {&port, open_pipe, close_pipe};

    assert(CarlinkSelectEndpoints(device,sizeof(device),config,sizeof(config),&endpoints));
    assert(endpoints.input_packet == 512 && endpoints.output_packet == 512);

    port.refuse = 0x01;
    assert(!CarlinkOpenPipes(&ops,&endpoints,&pipes));
    assert(port.opens == 2 && port.closes == 1 && port.closed[0] == 0x81);
    assert(!pipes.input && !pipes.output);

    port = (Port){0};
    assert(CarlinkOpenPipes(&ops,&endpoints,&pipes));
    assert(!CarlinkOpenPipes(&ops,&endpoints,&pipes));
    CarlinkClosePipes(&ops,&pipes);
    CarlinkClosePipes(&ops,&pipes);
    assert(port.opens == 2 && port.closes == 2);
    assert(port.closed[0] == 0x01 && port.closed[1] == 0x81);

    assert(!CarlinkSelectEndpoints(device,sizeof(device),config,sizeof(config)-1,&endpoints));
    config[21] = 3;
    assert(!CarlinkSelectEndpoints(device,sizeof(device),config,sizeof(config),&endpoints));
    config[21] = 2;
    config[27] = 0x81;
    assert(!CarlinkSelectEndpoints(device,sizeof(device),config,sizeof(config),&endpoints));
    config[27] = 0x01;
    config[14] = 8;
    assert(!CarlinkSelectEndpoints(device,sizeof(device),config,sizeof(config),&endpoints));
    config[14] = 0xff;
    device[10] = 0x20;
    assert(!CarlinkSelectEndpoints(device,sizeof(device),config,sizeof(config),&endpoints));
    puts("Carlink 1314:1521 USB checks passed.");
    return 0;
}

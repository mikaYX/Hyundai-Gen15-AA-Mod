#ifndef CARLINK_USB_H
#define CARLINK_USB_H

#include <stddef.h>
#include <stdint.h>

/* Deliberately limited to the Auto Box variant observed on this radio. */
typedef struct {
    uint8_t input, output;
    uint16_t input_packet, output_packet;
} CarlinkEndpoints;

typedef struct {
    void *context;
    int (*open)(void *context, uint8_t address, uintptr_t *pipe);
    void (*close)(void *context, uintptr_t pipe);
} CarlinkPipeOps;

typedef struct {
    uintptr_t input, output;
} CarlinkPipes;

static int CarlinkSelectEndpoints(const uint8_t *device, size_t device_size,
                                 const uint8_t *config, size_t config_size,
                                 CarlinkEndpoints *selected)
{
    CarlinkEndpoints found = {0, 0, 0, 0};
    size_t off, total, target_count = 0, endpoints = 0;
    int target = 0;

    if (!selected || !device || device_size < 18 || device[0] != 18 || device[1] != 1 ||
        device[8] != 0x14 || device[9] != 0x13 || device[10] != 0x21 || device[11] != 0x15)
        return 0;
    if (!config || config_size < 9 || config[0] != 9 || config[1] != 2 || config[5] != 1)
        return 0;
    total = config[2] | ((size_t)config[3] << 8);
    if (total < 9 || total > config_size)
        return 0;

    for (off = 9; off < total;) {
        const uint8_t *d = config + off;
        size_t length = d[0];
        if (length < 2 || length > total - off)
            return 0;
        if (d[1] == 4) {
            if (length < 9)
                return 0;
            target = d[2] == 0 && d[3] == 0;
            if (target && (++target_count != 1 || d[4] != 2 ||
                           d[5] != 0xff || d[6] != 0xf0 || d[7] != 0))
                return 0;
        } else if (target && d[1] == 5) {
            uint16_t max_packet;
            if (length < 7 || ++endpoints > 2 || (d[3] & 3) != 2)
                return 0;
            max_packet = (uint16_t)(d[4] | ((uint16_t)d[5] << 8));
            if (max_packet != 64 && max_packet != 512)
                return 0;
            if (d[2] == 0x81 && !found.input) {
                found.input = d[2];
                found.input_packet = max_packet;
            } else if (d[2] == 0x01 && !found.output) {
                found.output = d[2];
                found.output_packet = max_packet;
            } else {
                return 0;
            }
        }
        off += length;
    }

    if (target_count != 1 || !found.input || !found.output)
        return 0;
    *selected = found;
    return 1;
}

/* The backend owns the interface and serializes calls with disconnect. */
static void CarlinkClosePipes(const CarlinkPipeOps *ops, CarlinkPipes *pipes)
{
    if (pipes->output)
        ops->close(ops->context, pipes->output);
    if (pipes->input)
        ops->close(ops->context, pipes->input);
    pipes->input = pipes->output = 0;
}

static int CarlinkOpenPipes(const CarlinkPipeOps *ops, const CarlinkEndpoints *selected,
                           CarlinkPipes *pipes)
{
    if (!ops || !ops->open || !ops->close || !selected || !pipes ||
        pipes->input || pipes->output ||
        selected->input != 0x81 || selected->output != 0x01)
        return 0;
    if (!ops->open(ops->context, selected->input, &pipes->input) || !pipes->input ||
        !ops->open(ops->context, selected->output, &pipes->output) || !pipes->output) {
        CarlinkClosePipes(ops, pipes);
        return 0;
    }
    return 1;
}
#endif

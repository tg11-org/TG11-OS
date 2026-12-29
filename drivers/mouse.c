#include "mouse.h"
#include "arch.h"
#include "timer.h"

static unsigned char mouse_packet[3];
static int mouse_packet_index = 0;
static unsigned long mouse_last_time = 0;
static volatile int mouse_x = 0;
static volatile int mouse_y = 0;
static volatile int mouse_buttons = 0;

int mouse_get_x(void)       { return mouse_x; }
int mouse_get_y(void)       { return mouse_y; }
int mouse_get_buttons(void) { return mouse_buttons; }

/* How often to look for an answer. Each look takes about a microsecond. */
#define MOUSE_WAIT_SHORT 100000U
#define MOUSE_WAIT_LONG  1500000U

static void mouse_send(unsigned short port, unsigned char byte)
{
    unsigned int timeout = MOUSE_WAIT_SHORT;
    while (timeout-- && (arch_inb(0x64) & 0x02));
    arch_outb(port, byte);
}

/* Returns -1 without an answer */
static int mouse_read(unsigned int timeout)
{
    while (timeout--)
        if (arch_inb(0x64) & 0x01) return arch_inb(0x60);
    return -1;
}

/* Keys that were pressed before, and answers that nobody read */
static void mouse_drop_old_bytes(void)
{
    int i;
    for (i = 0; i < 64 && (arch_inb(0x64) & 0x01); i++) arch_inb(0x60);
}

static void mouse_configure(unsigned char settings)
{
    mouse_send(0x64, 0x60);
    mouse_send(0x60, settings);
}

/* Returns 1 if the mouse has understood */
static int mouse_tell(unsigned char byte)
{
    int attempt, i;
    for (attempt = 0; attempt < 3; attempt++)
    {
        mouse_send(0x64, 0xD4); /* the next byte goes to the mouse */
        mouse_send(0x60, byte);
        for (i = 0; i < 8; i++)
        {
            int answer = mouse_read(MOUSE_WAIT_SHORT);
            if (answer < 0) return 0;
            if (answer == 0xFA) return 1;
            if (answer == 0xFE) break; /* it wants to hear that again */
        }
    }
    return 0;
}

/* Interrupts are off here. An old byte that is taken for an answer would spoil
   everything after it, so nobody else may speak meanwhile. */
void mouse_init(void)
{
    int settings, is_there;

    if (arch_inb(0x64) == 0xFF) return; /* no such controller */
    mouse_send(0x64, 0xAD); /* the keyboard has to wait */
    mouse_send(0x64, 0xA7); /* and the mouse */
    mouse_drop_old_bytes();
    mouse_send(0x64, 0x20);
    settings = mouse_read(MOUSE_WAIT_SHORT);
    if (settings < 0) settings = 0x45; /* the usual ones */
    settings &= 0xCF;

    mouse_configure((unsigned char)((settings | 0x10) & 0xFC)); /* only the mouse, no interrupts */
    mouse_send(0x64, 0xA8);
    is_there = mouse_tell(0xFF); /* start again, which takes up to a second */
    if (is_there)
    {
        mouse_read(MOUSE_WAIT_LONG);
        mouse_read(MOUSE_WAIT_SHORT);
        mouse_tell(0xF6); /* defaults */
    }
    mouse_drop_old_bytes();

    /* Interrupts 1 and 12. They come first, so that every byte after the last
       answer belongs to a movement and is kept. */
    mouse_configure((unsigned char)(settings | 0x13));
    if (is_there) mouse_tell(0xF4); /* send movements */
    mouse_send(0x64, 0xAE);
}

void mouse_handle_byte(unsigned char byte)
{
    /* The rest of a packet follows at once. After a fifth of a second it is lost. */
    unsigned long now = timer_ticks();
    if (now - mouse_last_time > 20) mouse_packet_index = 0;
    mouse_last_time = now;

    /* First byte must have bit 3 set; drop garbage bytes */
    if (mouse_packet_index == 0 && !(byte & 0x08))
    {
        return;
    }

    mouse_packet[mouse_packet_index++] = byte;

    if (mouse_packet_index == 3)
    {
        unsigned char s = mouse_packet[0];
        int dx = (int)mouse_packet[1] - ((s & 0x10) ? 256 : 0);
        int dy = (int)mouse_packet[2] - ((s & 0x20) ? 256 : 0);

        mouse_buttons  = s & 0x07;
        mouse_x       += dx;
        mouse_y       -= dy; /* PS/2 dy is inverted vs. screen coords */

        mouse_packet_index = 0;
    }
}

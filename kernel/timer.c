#include "timer.h"

#include "arch.h"

#define PIT_COMMAND_PORT 0x43
#define PIT_CHANNEL0_PORT 0x40
#define PIT_BASE_HZ 1193182UL
#define PIT_TICK_HZ 100UL

/* The timer in the CPU (local APIC), for computers without a running PIT. */
#define APIC_BASE_MSR 0x1BUL
#define APIC_ENABLED (1UL << 11)
#define APIC_X2 (1UL << 10)
#define APIC_X2_MSRS 0x800UL
#define APIC_EOI 0x0B0UL
#define APIC_SPURIOUS 0x0F0UL
#define APIC_TIMER 0x320UL
#define APIC_LINT0 0x350UL
#define APIC_START 0x380UL
#define APIC_NOW 0x390UL
#define APIC_DIVIDE 0x3E0UL
#define APIC_MASKED (1U << 16)
#define APIC_PERIODIC (1U << 17)
#define APIC_FROM_PIC 0x700U
#define APIC_BY_16 0x3U
#define TIMER_VECTOR 0x20U

static volatile unsigned long system_ticks = 0;
static int apic_ticks = 0;

static unsigned int apic_read(unsigned long reg)
{
    unsigned long base = arch_rdmsr(APIC_BASE_MSR);
    if ((base & APIC_X2) != 0) return (unsigned int)arch_rdmsr(APIC_X2_MSRS + (reg >> 4));
    return *(volatile unsigned int *)((base & 0xFFFFF000UL) + reg);
}

static void apic_write(unsigned long reg, unsigned int value)
{
    unsigned long base = arch_rdmsr(APIC_BASE_MSR);
    if ((base & APIC_X2) != 0) arch_wrmsr(APIC_X2_MSRS + (reg >> 4), value);
    else *(volatile unsigned int *)((base & 0xFFFFF000UL) + reg) = value;
}

static int has_apic(void)
{
    unsigned int a = 1, b, c = 0, d;
    __asm__ volatile("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d));
    return (d & (1U << 9)) != 0;
}

/* Lets interrupts from the PIC through. A BIOS does this itself, UEFI may not. */
static void apic_let_pic_through(void)
{
    unsigned long base = arch_rdmsr(APIC_BASE_MSR);
    if ((base & APIC_ENABLED) == 0) return; /* then the PIC is connected directly */
    if ((apic_read(APIC_SPURIOUS) & 0x100U) == 0) apic_write(APIC_SPURIOUS, 0x1FFU);
    if ((apic_read(APIC_LINT0) & APIC_MASKED) != 0) apic_write(APIC_LINT0, APIC_FROM_PIC);
}

static unsigned int pit_now(void)
{
    unsigned int low;
    arch_outb(PIT_COMMAND_PORT, 0x00);
    low = arch_inb(PIT_CHANNEL0_PORT);
    return low | ((unsigned int)arch_inb(PIT_CHANNEL0_PORT) << 8);
}

/* Many computers since about 2018 switch the PIT off to save power. */
static int pit_runs(void)
{
    unsigned int first = pit_now();
    int i;
    for (i = 0; i < 1000; i++)
    {
        arch_io_wait();
        if (pit_now() != first) return 1;
    }
    return 0;
}

static unsigned char clock_second(void)
{
    arch_outb(0x70, 0x00);
    return arch_inb(0x71);
}

static int wait_for_next_second(void)
{
    unsigned char now = clock_second();
    unsigned long i;
    for (i = 0; i < 10000000UL; i++)
        if (clock_second() != now) return 1;
    return 0;
}

/* Measures the timer in the CPU with the clock on the mainboard, for up to two
 * seconds, and lets it tick instead of the PIT. */
static void apic_start_ticks(void)
{
    unsigned int per_second;
    if ((arch_rdmsr(APIC_BASE_MSR) & APIC_ENABLED) == 0) return;
    apic_write(APIC_TIMER, APIC_MASKED | TIMER_VECTOR);
    apic_write(APIC_DIVIDE, APIC_BY_16);
    if (!wait_for_next_second()) return;
    apic_write(APIC_START, 0xFFFFFFFFU);
    if (!wait_for_next_second()) return;
    per_second = 0xFFFFFFFFU - apic_read(APIC_NOW);
    if (per_second < PIT_TICK_HZ) return;
    apic_ticks = 1;
    apic_write(APIC_TIMER, APIC_PERIODIC | TIMER_VECTOR);
    apic_write(APIC_START, per_second / PIT_TICK_HZ);
}

void timer_init(void)
{
    unsigned long divisor = PIT_BASE_HZ / PIT_TICK_HZ;

    arch_outb(PIT_COMMAND_PORT, 0x36);
    arch_outb(PIT_CHANNEL0_PORT, (unsigned char)(divisor & 0xFF));
    arch_outb(PIT_CHANNEL0_PORT, (unsigned char)((divisor >> 8) & 0xFF));

    if (!has_apic()) return;
    apic_let_pic_through();
    if (!pit_runs()) apic_start_ticks();
}

int timer_end_of_interrupt(void)
{
    if (!apic_ticks) return 0;
    apic_write(APIC_EOI, 0);
    return 1;
}

void timer_tick_handle_irq(void)
{
    system_ticks++;
}

unsigned long timer_ticks(void)
{
    return system_ticks;
}

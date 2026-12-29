#ifndef TG11_TERMINAL_H
#define TG11_TERMINAL_H

void terminal_init(unsigned long mb2_info_addr);
void terminal_poll(void);
void terminal_enqueue_scancode(unsigned char scancode);
/* The oldest key that nobody has read yet, or -1. For the panic screens. */
int terminal_dequeue_scancode(void);
void terminal_write(const char *str);
void terminal_write_line(const char *str);
/* Called first thing by the panic handlers: stops output capture (pipes,
   GUI terminals) and drawing suppression so panic text is always shown. */
void terminal_panic_prepare(void);
/* After a recoverable user-program fault: put back the capture and
   drawing state that terminal_panic_prepare() saved. */
void terminal_panic_restore(void);
void terminal_write_hex64(unsigned long v);
void terminal_write_hex8(unsigned char v);
int terminal_read_line(char *out, unsigned long out_size);
int terminal_input_available(void);

#endif

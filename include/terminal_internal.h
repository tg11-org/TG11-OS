#ifndef TG11_TERMINAL_INTERNAL_H
#define TG11_TERMINAL_INTERNAL_H

/* What kernel/terminal.c shares with kernel/gui.c. Not for other files:
   the public functions are in terminal.h. */

#define INPUT_BUFFER_SIZE 128
#define SCANCODE_QUEUE_SIZE 256

/* Input line and keyboard state */
extern unsigned char terminal_text_color;
extern int terminal_output_capture;
extern unsigned long terminal_output_buf_size;
extern unsigned long terminal_output_buf_len;
extern char *terminal_output_buf;
extern int suppress_prompt;
extern unsigned long input_length;
extern char input_buffer[INPUT_BUFFER_SIZE];
extern unsigned long terminal_output_attr_size;
extern unsigned char *terminal_output_attr_buf;
extern int shift_held;
extern volatile unsigned long scancode_queue_tail;
extern volatile unsigned long scancode_queue_head;
extern volatile unsigned char scancode_queue[SCANCODE_QUEUE_SIZE];
extern char fat_cwd[128];
extern int ctrl_held;
extern int alt_held;

/* Helpers and commands in terminal.c */
char translate_scancode(unsigned char sc);
int string_starts_with(const char *text, const char *prefix);
int string_equals_ci(const char *a, const char *b);
int string_equals(const char *a, const char *b);
void run_command_dispatch(void);
void terminal_history_add(const char *command);
const char *terminal_history_entry(int back);
unsigned char rtc_read(unsigned char reg);
int fat_resolve_path(const char *input, char *out, unsigned long out_size);
int fat_mode_active(void);
void cmd_exec(const char *args);
int bcd_to_bin(unsigned char bcd);

/* The desktop, in gui.c */
extern int gui_active;
void cmd_gui(const char *args);

#endif

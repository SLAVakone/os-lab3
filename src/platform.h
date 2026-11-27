#ifndef PLATFORM_H
#define PLATFORM_H

#include <stddef.h>
#include <stdint.h>

/* Строка времени с миллисекундами: "2026-11-27 18:38:12.345" */
void time_str(char *buf, size_t size);

/* Монотонные часы в миллисекундах (для таймера) */
int64_t mono_ms(void);

/* Пауза на ms миллисекунд */
void sleep_ms(int ms);

/* PID своего процесса */
int64_t my_pid(void);

/* Путь к своему исполняемому файлу */
const char *self_path(void);

#endif

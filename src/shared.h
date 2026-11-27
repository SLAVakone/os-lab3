#ifndef SHARED_H
#define SHARED_H

#include <stdint.h>

struct SharedData {
    uint32_t magic;         /* признак, что память уже заполнена */
    int32_t  attached;      /* сколько процессов подключено */
    int64_t  counter;       /* счётчик */
    int64_t  leader_pid;    /* PID ведущего, 0 - место свободно */
    int64_t  leader_beat;   /* когда ведущий последний раз отмечался, мс */
};

/* Создать общую память или подключиться к существующей. true - успех */
bool         shared_open(const char *name);
/* Отключиться; если процесс был последний - удалить объект */
void         shared_close();
/* Взять межпроцессный замок */
void         shared_lock();
/* Освободить межпроцессный замок */
void         shared_unlock();
/* Указатель на общие данные */
SharedData * shared_data();

#endif

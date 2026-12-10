#ifndef COMMANDS_H
#define COMMANDS_H

/* Функция команды получает аргументы так же, как main(argc, argv) */
typedef void (*cmd_fn)(int argc, char **argv);

/* Описание одной команды оболочки */
typedef struct {
    const char *name;   /* имя, которое вводит пользователь */
    const char *usage;  /* подсказка по синтаксису */
    const char *help;   /* краткое описание */
    cmd_fn fn;          /* функция, которая выполняет команду */
} command_t;

/* Найти команду по имени. Возвращает NULL, если такой команды нет. */
const command_t *commands_find(const char *name);

#endif

/* Shell behavior based on the ehshell project by Simon Xiao (xiaoapeng). */
#include <nsshell/nsshell.h>

#include <limits.h>
#include <string.h>

enum {
    ESCAPE_NONE,
    ESCAPE_START,
    ESCAPE_CSI,
    ESCAPE_SS3,
    ESCAPE_STRING,
    ESCAPE_STRING_END
};

static const char help_name[] = "help";
static const char help_description[] = "List commands or show help for one command";
static const nsshell_command_t *registered_commands[NSSHELL_MAX_COMMANDS];
static size_t registered_command_count;

size_t nsshell_write(nsshell_t *shell, const void *data, size_t size)
{
    if (shell == NULL || shell->write == NULL || data == NULL) {
        return 0;
    }
    const unsigned char *bytes = data;
    size_t used = 0;
    while (used < size) {
        const size_t accepted = shell->write(shell->write_context, bytes + used, size - used);
        if (accepted == 0 || accepted > size - used) {
            break;
        }
        used += accepted;
    }
    return used;
}

static void write_text(nsshell_t *shell, const char *text)
{
    (void)nsshell_write(shell, text, strlen(text));
}

void nsshell_prompt(nsshell_t *shell)
{
    if (shell != NULL && shell->prompt != NULL) {
        write_text(shell, shell->prompt);
    }
}

static void redraw(nsshell_t *shell)
{
    write_text(shell, "\r\x1b[2K");
    nsshell_prompt(shell);
    (void)nsshell_write(shell, shell->line, shell->cursor);
    if (shell->cursor != shell->length) {
        write_text(shell, "\x1b" "7");
        (void)nsshell_write(shell, shell->line + shell->cursor, shell->length - shell->cursor);
        write_text(shell, "\x1b" "8");
    }
}

static bool valid_command_name(const char *name)
{
    if (name == NULL || *name == '\0' || strcmp(name, help_name) == 0) {
        return false;
    }
    for (const unsigned char *character = (const unsigned char *)name; *character; ++character) {
        if (*character < '!' || *character > '~' || *character == '"' ||
            *character == '\'' || *character == '\\') {
            return false;
        }
    }
    return true;
}

static const nsshell_command_t *find_command(const char *name)
{
    for (size_t index = 0; index < registered_command_count; ++index) {
        if (strcmp(name, registered_commands[index]->name) == 0) {
            return registered_commands[index];
        }
    }
    return NULL;
}

int nsshell_register_commands(const nsshell_command_t *commands, size_t count)
{
    if (commands == NULL || count == 0 || count > NSSHELL_MAX_COMMANDS - registered_command_count) {
        return -1;
    }
    for (size_t index = 0; index < count; ++index) {
        const char *name = commands[index].name;
        if (!valid_command_name(name) || commands[index].handler == NULL || find_command(name) != NULL) {
            return -1;
        }
        for (size_t prior = 0; prior < index; ++prior) {
            if (strcmp(name, commands[prior].name) == 0) {
                return -1;
            }
        }
    }
    for (size_t index = 0; index < count; ++index) {
        registered_commands[registered_command_count++] = &commands[index];
    }
    return 0;
}

void nsshell_unregister_commands(const nsshell_command_t *commands, size_t count)
{
    if (commands == NULL || count == 0 || count > registered_command_count) {
        return;
    }
    for (size_t index = 0; index <= registered_command_count - count; ++index) {
        if (registered_commands[index] != commands) {
            continue;
        }
        for (size_t offset = 1; offset < count; ++offset) {
            if (registered_commands[index + offset] != &commands[offset]) {
                return;
            }
        }
        const size_t remaining = registered_command_count - index - count;
        memmove(&registered_commands[index], &registered_commands[index + count],
                remaining * sizeof(registered_commands[0]));
        registered_command_count -= count;
        return;
    }
}

int nsshell_init(nsshell_t *shell, const char *prompt, nsshell_write_fn write,
                 void *write_context, void *command_context)
{
    if (shell == NULL || write == NULL) {
        return -1;
    }
    *shell = (nsshell_t){
        .prompt = prompt != NULL ? prompt : "nsshell> ",
        .write = write,
        .write_context = write_context,
        .command_context = command_context,
    };
    return 0;
}

static bool space(char value)
{
    return value == ' ' || value == '\t';
}

static int parse_arguments(char *line, const char *argv[], const char **error)
{
    char *read = line;
    char *write = line;
    int argc = 0;
    while (*read != '\0') {
        if (space(*read)) {
            ++read;
            continue;
        }
        if (argc == NSSHELL_MAX_ARGS) {
            *error = "Error: too many arguments\r\n";
            return -1;
        }
        argv[argc++] = write;
        char quote = '\0';
        while (*read != '\0' && (quote != '\0' || !space(*read))) {
            const char value = *read++;
            if (value == '\\') {
                if (*read == '\0') {
                    *error = "Error: incomplete escape\r\n";
                    return -1;
                }
                *write++ = *read++;
            } else if (value == quote) {
                quote = '\0';
            } else if (quote == '\0' && (value == '\'' || value == '"')) {
                quote = value;
            } else {
                *write++ = value;
            }
        }
        if (quote != '\0') {
            *error = "Error: unclosed quote\r\n";
            return -1;
        }
        if (*read != '\0') {
            ++read;
        }
        *write++ = '\0';
    }
    argv[argc] = NULL;
    return argc;
}

static void print_help_entry(nsshell_t *shell, const char *name, const char *description)
{
    write_text(shell, name);
    if (description != NULL && *description != '\0') {
        write_text(shell, " - ");
        write_text(shell, description);
    }
    write_text(shell, "\r\n");
}

static void unknown_command(nsshell_t *shell, const char *name)
{
    write_text(shell, "Error: unknown command: ");
    write_text(shell, name);
    write_text(shell, "\r\n");
}

static void command_help(nsshell_t *shell, int argc, const char *const argv[])
{
    if (argc == 1) {
        print_help_entry(shell, help_name, help_description);
        for (size_t index = 0; index < registered_command_count; ++index) {
            const nsshell_command_t *command = registered_commands[index];
            print_help_entry(shell, command->name, command->description);
        }
    } else if (argc != 2) {
        write_text(shell, "Usage: help [command]\r\n");
    } else if (strcmp(argv[1], help_name) == 0) {
        print_help_entry(shell, help_name, help_description);
    } else {
        const nsshell_command_t *command = find_command(argv[1]);
        if (command != NULL) {
            print_help_entry(shell, command->name, command->description);
        } else {
            unknown_command(shell, argv[1]);
        }
    }
}

static void print_command_status(nsshell_t *shell, int status)
{
    /* One decimal digit per bit is an upper bound, including for INT_MIN. */
    char number[sizeof(status) * CHAR_BIT + 1];
    char *start = number + sizeof(number);
    unsigned int magnitude = status < 0 ? 0u - (unsigned int)status : (unsigned int)status;
    do {
        *--start = (char)('0' + (magnitude % 10u));
        magnitude /= 10u;
    } while (magnitude != 0u);
    if (status < 0) {
        *--start = '-';
    }
    write_text(shell, "Error: command failed (");
    (void)nsshell_write(shell, start, (size_t)(number + sizeof(number) - start));
    write_text(shell, ")\r\n");
}

static void execute_line(nsshell_t *shell)
{
    const char *argv[NSSHELL_MAX_ARGS + 1];
    const char *error = NULL;
    shell->line[shell->length] = '\0';
    const int argc = parse_arguments(shell->line, argv, &error);
    if (argc < 0) {
        write_text(shell, error);
    } else if (argc != 0 && strcmp(argv[0], help_name) == 0) {
        command_help(shell, argc, argv);
    } else if (argc != 0) {
        const nsshell_command_t *command = find_command(argv[0]);
        if (command == NULL) {
            unknown_command(shell, argv[0]);
        } else {
            const int status = command->handler(shell, argc, argv, shell->command_context);
            if (status != 0) {
                print_command_status(shell, status);
            }
        }
    }
}

static void reset_line(nsshell_t *shell)
{
    shell->length = 0;
    shell->cursor = 0;
    shell->line_overflow = false;
}

static size_t common_prefix(const char *first, const char *next, size_t limit)
{
    size_t length = 0;
    while (length < limit && first[length] == next[length]) {
        ++length;
    }
    return length;
}

static void complete_command(nsshell_t *shell)
{
    if (shell->cursor == 0 || shell->cursor != shell->length || shell->line_overflow) {
        return;
    }
    for (size_t index = 0; index < shell->length; ++index) {
        if (space(shell->line[index])) {
            return;
        }
    }

    const char *first = NULL;
    size_t matches = 0;
    size_t prefix = 0;
    for (size_t index = 0; index <= registered_command_count; ++index) {
        const char *name = index == 0 ? help_name : registered_commands[index - 1]->name;
        if (strncmp(name, shell->line, shell->length) != 0) {
            continue;
        }
        ++matches;
        if (matches == 1) {
            first = name;
            prefix = strlen(name);
        } else {
            prefix = common_prefix(first, name, prefix);
            if (matches == 2) {
                write_text(shell, "\r\n");
                write_text(shell, first);
            }
            write_text(shell, "  ");
            write_text(shell, name);
        }
    }

    if (matches == 0) {
        return;
    }
    if (prefix < sizeof(shell->line)) {
        memcpy(shell->line, first, prefix);
        shell->length = prefix;
        shell->cursor = prefix;
    }
    if (matches > 1) {
        write_text(shell, "\r\n");
        nsshell_prompt(shell);
        (void)nsshell_write(shell, shell->line, shell->length);
    } else {
        redraw(shell);
    }
}

static bool utf8_continuation(char value)
{
    return ((unsigned char)value & 0xc0u) == 0x80u;
}

static size_t position_left(const nsshell_t *shell)
{
    size_t position = shell->cursor;
    if (position != 0) {
        --position;
        while (position != 0 && utf8_continuation(shell->line[position])) {
            --position;
        }
    }
    return position;
}

static size_t position_right(const nsshell_t *shell)
{
    size_t position = shell->cursor;
    if (position != shell->length) {
        ++position;
        while (position < shell->length && utf8_continuation(shell->line[position])) {
            ++position;
        }
    }
    return position;
}

static void move_cursor(nsshell_t *shell, size_t position)
{
    if (position != shell->cursor) {
        shell->cursor = position;
        redraw(shell);
    }
}

static void remove_text(nsshell_t *shell, size_t start, size_t end)
{
    if (start != end) {
        memmove(shell->line + start, shell->line + end, shell->length - end);
        shell->length -= end - start;
        shell->cursor = start;
        redraw(shell);
    }
}

static void insert_byte(nsshell_t *shell, unsigned char byte)
{
    if (shell->line_overflow) {
        return;
    }
    if (shell->length + 1 == sizeof(shell->line)) {
        shell->line_overflow = true;
        write_text(shell, "\a");
        return;
    }
    const bool append = shell->cursor == shell->length;
    if (!append) {
        memmove(shell->line + shell->cursor + 1, shell->line + shell->cursor,
                shell->length - shell->cursor);
    }
    shell->line[shell->cursor++] = (char)byte;
    ++shell->length;
    if (append) {
        (void)nsshell_write(shell, &byte, 1);
    } else {
        redraw(shell);
    }
}

static void handle_escape_key(nsshell_t *shell, unsigned char key, uint8_t parameter_count)
{
    if (parameter_count == 1 && key == '~') {
        switch (shell->escape_parameter) {
        case '1':
        case '7':
            move_cursor(shell, 0);
            break;
        case '3':
            remove_text(shell, shell->cursor, position_right(shell));
            break;
        case '4':
        case '8':
            move_cursor(shell, shell->length);
            break;
        default:
            break;
        }
    } else if (parameter_count == 0) {
        switch (key) {
        case 'C':
            move_cursor(shell, position_right(shell));
            break;
        case 'D':
            move_cursor(shell, position_left(shell));
            break;
        case 'F':
            move_cursor(shell, shell->length);
            break;
        case 'H':
            move_cursor(shell, 0);
            break;
        default:
            break;
        }
    }
}

static void parse_escape(nsshell_t *shell, unsigned char byte)
{
    switch (shell->escape_state) {
    case ESCAPE_START:
        shell->escape_length = 0;
        switch (byte) {
        case '[':
            shell->escape_state = ESCAPE_CSI;
            break;
        case 'O':
            shell->escape_state = ESCAPE_SS3;
            break;
        case ']':
        case 'P':
        case '^':
        case '_':
            shell->escape_state = ESCAPE_STRING;
            break;
        default:
            shell->escape_state = ESCAPE_NONE;
            break;
        }
        break;
    case ESCAPE_CSI:
        if (byte >= 0x40 && byte <= 0x7e) {
            shell->escape_state = ESCAPE_NONE;
            handle_escape_key(shell, byte, shell->escape_length);
        } else if (byte >= 0x20 && byte <= 0x3f) {
            if (shell->escape_length == 0) {
                shell->escape_parameter = byte;
            }
            if (shell->escape_length < 2) {
                ++shell->escape_length;
            }
        } else {
            shell->escape_state = byte == 0x1b ? ESCAPE_START : ESCAPE_NONE;
        }
        break;
    case ESCAPE_SS3:
        shell->escape_state = ESCAPE_NONE;
        handle_escape_key(shell, byte, 0);
        break;
    case ESCAPE_STRING:
        if (byte == 0x1b) {
            shell->escape_state = ESCAPE_STRING_END;
        } else if (byte == '\a') {
            shell->escape_state = ESCAPE_NONE;
        }
        break;
    case ESCAPE_STRING_END:
        if (byte != 0x1b) {
            shell->escape_state = byte == '\\' || byte == '\a' ? ESCAPE_NONE : ESCAPE_STRING;
        }
        break;
    default:
        break;
    }
}

static void handle_byte(nsshell_t *shell, unsigned char byte)
{
    const bool skip_lf = shell->skip_lf;
    shell->skip_lf = byte == '\r';
    if (byte == '\r' || byte == '\n') {
        shell->escape_state = ESCAPE_NONE;
        if (byte != '\n' || !skip_lf) {
            write_text(shell, "\r\n");
            if (shell->line_overflow) {
                write_text(shell, "Error: line too long\r\n");
            } else {
                execute_line(shell);
            }
            reset_line(shell);
            nsshell_prompt(shell);
        }
    } else if (byte == 0x03) {
        shell->escape_state = ESCAPE_NONE;
        reset_line(shell);
        write_text(shell, "^C\r\n");
        nsshell_prompt(shell);
    } else if (shell->escape_state != ESCAPE_NONE) {
        parse_escape(shell, byte);
    } else {
        switch (byte) {
        case '\b':
        case 0x7f:
            remove_text(shell, position_left(shell), shell->cursor);
            break;
        case '\t':
            complete_command(shell);
            break;
        case 0x15:
            reset_line(shell);
            redraw(shell);
            break;
        case 0x1b:
            shell->escape_state = ESCAPE_START;
            break;
        default:
            if (byte >= 0x20) {
                insert_byte(shell, byte);
            }
            break;
        }
    }
}

size_t nsshell_feed(nsshell_t *shell, const void *data, size_t size)
{
    if (shell == NULL || shell->write == NULL || data == NULL) {
        return 0;
    }
    const unsigned char *bytes = data;
    for (size_t index = 0; index < size; ++index) {
        handle_byte(shell, bytes[index]);
    }
    return size;
}

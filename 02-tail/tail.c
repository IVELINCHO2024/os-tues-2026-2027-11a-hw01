#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#define LINES 10
#define BUF_SIZE 4096

static const char *prog = "./tail";

/* Записва целия буфер в stdout; при грешка печата съобщение и връща -1. */
static int write_all(const char *buf, size_t len) {
  while (len > 0) {
    ssize_t w = write(STDOUT_FILENO, buf, len);
    if (w < 0) {
      if (errno == EINTR) {
        continue;
      }
      fprintf(stderr, "%s: error writing 'standard output': %s\n", prog,
              strerror(errno));
      return -1;
    }
    buf += w;
    len -= (size_t)w;
  }
  return 0;
}

static int write_str(const char *s) { return write_all(s, strlen(s)); }

/* read с повторение при EINTR */
static ssize_t read_retry(int fd, void *buf, size_t n) {
  ssize_t r;
  do {
    r = read(fd, buf, n);
  } while (r < 0 && errno == EINTR);
  return r;
}

/*
 * Намира отместването, от което започват последните LINES реда.
 * Връща -1 при грешка (съобщението е вече изведено).
 */
static off_t find_start(int fd, const char *name, off_t size) {
  char buf[BUF_SIZE];
  int newlines = 0;
  off_t pos = size;
  int first = 1; /* още не сме видели последния байт */

  while (pos > 0) {
    size_t chunk = pos > BUF_SIZE ? BUF_SIZE : (size_t)pos;
    pos -= (off_t)chunk;

    if (lseek(fd, pos, SEEK_SET) == (off_t)-1) {
      fprintf(stderr, "%s: error reading '%s': %s\n", prog, name,
              strerror(errno));
      return -1;
    }

    size_t got = 0;
    while (got < chunk) {
      ssize_t r = read_retry(fd, buf + got, chunk - got);
      if (r < 0) {
        fprintf(stderr, "%s: error reading '%s': %s\n", prog, name,
                strerror(errno));
        return -1;
      }
      if (r == 0) {
        break;
      }
      got += (size_t)r;
    }

    for (size_t i = got; i > 0; i--) {
      if (first) {
        first = 0;
        if (buf[i - 1] == '\n') {
          continue; /* завършващият нов ред не започва нов ред */
        }
      }
      if (buf[i - 1] == '\n') {
        newlines++;
        if (newlines == LINES) {
          return pos + (off_t)i;
        }
      }
    }
  }
  return 0;
}

/* Обработва един файл. Връща 0 при успех, 1 при грешка в файла,
 * -1 при грешка при запис в stdout (фатална). */
static int do_file(const char *name, int show_header, int *printed_any) {
  int fd = open(name, O_RDONLY);
  if (fd < 0) {
    fprintf(stderr, "%s: cannot open '%s' for reading: %s\n", prog, name,
            strerror(errno));
    return 1;
  }

  /* Проба за четене - при директория дава EISDIR. */
  char probe;
  if (read_retry(fd, &probe, 1) < 0) {
    fprintf(stderr, "%s: error reading '%s': %s\n", prog, name,
            strerror(errno));
    close(fd);
    return 1;
  }

  off_t size = lseek(fd, 0, SEEK_END);
  if (size == (off_t)-1) {
    fprintf(stderr, "%s: error reading '%s': %s\n", prog, name,
            strerror(errno));
    close(fd);
    return 1;
  }

  off_t start = find_start(fd, name, size);
  if (start < 0) {
    close(fd);
    return 1;
  }

  if (show_header) {
    if ((*printed_any && write_str("\n") < 0) ||
        write_str("==> ") < 0 || write_str(name) < 0 ||
        write_str(" <==\n") < 0) {
      close(fd);
      return -1;
    }
  }
  *printed_any = 1;

  if (lseek(fd, start, SEEK_SET) == (off_t)-1) {
    fprintf(stderr, "%s: error reading '%s': %s\n", prog, name,
            strerror(errno));
    close(fd);
    return 1;
  }

  char buf[BUF_SIZE];
  int status = 0;
  for (;;) {
    ssize_t r = read_retry(fd, buf, sizeof buf);
    if (r < 0) {
      fprintf(stderr, "%s: error reading '%s': %s\n", prog, name,
              strerror(errno));
      status = 1;
      break;
    }
    if (r == 0) {
      break;
    }
    if (write_all(buf, (size_t)r) < 0) {
      status = -1;
      break;
    }
  }

  if (close(fd) < 0) {
    fprintf(stderr, "%s: error reading '%s': %s\n", prog, name,
            strerror(errno));
    if (status == 0) {
      status = 1;
    }
  }
  return status;
}

int main(int argc, char const *argv[]) {
  if (argc > 0) {
    prog = argv[0];
  }

  int nfiles = argc - 1;
  if (nfiles < 1) {
    fprintf(stderr, "%s: missing file operand\n", prog);
    return 1;
  }

  int show_header = nfiles > 1;
  int printed_any = 0;
  int exit_code = 0;

  for (int i = 1; i < argc; i++) {
    int r = do_file(argv[i], show_header, &printed_any);
    if (r < 0) {
      return 1;
    }
    if (r > 0) {
      exit_code = 1;
    }
  }
  return exit_code;
}

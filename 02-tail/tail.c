#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int write_all(int fd, const char *buffer, size_t length) {
  size_t written = 0;

  while (written < length) {
    ssize_t result = write(fd, buffer + written, length - written);
    if (result < 0) {
      if (errno == EINTR)
        continue;
      return -1;
    }
    if (result == 0)
      return -1;
    written += (size_t)result;
  }

  return 0;
}

static int read_file(int fd, char **buffer, size_t *length) {
  struct stat file_info;
  if (fstat(fd, &file_info) < 0)
    return -1;
  if (S_ISDIR(file_info.st_mode)) {
    errno = EISDIR;
    return -1;
  }

  off_t size = lseek(fd, 0, SEEK_END);
  if (size < 0)
    return -1;

  if (lseek(fd, 0, SEEK_SET) < 0)
    return -1;

  char *data = NULL;
  if (size > 0) {
    data = malloc((size_t)size);
    if (data == NULL)
      return -1;
  }

  size_t total = 0;
  while (total < (size_t)size) {
    ssize_t result = read(fd, data + total, (size_t)size - total);
    if (result < 0) {
      if (errno == EINTR)
        continue;
      free(data);
      return -1;
    }
    if (result == 0)
      break;
    total += (size_t)result;
  }

  *buffer = data;
  *length = total;
  return 0;
}

static void error_reading(const char *path) {
  fprintf(stderr, "./tail: error reading '%s': %s\n", path, strerror(errno));
}

static void error_writing(void) {
  fprintf(stderr, "./tail: error writing 'standard output': %s\n", strerror(errno));
}

int main(int argc, char const *argv[]) {
  int output_written = 0;
  int previous_ended_with_newline = 0;
  int previous_was_empty = 0;
  int multiple = argc > 2;

  for (int i = 1; i < argc; ++i) {
    const char *path = argv[i];
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
      fprintf(stderr, "./tail: cannot open '%s' for reading: %s\n",
              path, strerror(errno));
      continue;
    }

    char *data = NULL;
    size_t length = 0;
    errno = 0;
    if (read_file(fd, &data, &length) < 0) {
      error_reading(path);
      close(fd);
      continue;
    }

    if (output_written && multiple) {
      const char *separator = previous_was_empty || previous_ended_with_newline
                                  ? "\n"
                                  : "\n\n";
      size_t separator_length = previous_was_empty || previous_ended_with_newline
                                    ? 1
                                    : 2;
      if (write_all(STDOUT_FILENO, separator, separator_length) < 0) {
        error_writing();
        free(data);
        close(fd);
        return 1;
      }
    }

    if (multiple) {
      char header[4096];
      int header_length = snprintf(header, sizeof(header), "==> %s <==\n", path);
      if (header_length < 0 || (size_t)header_length >= sizeof(header) ||
          write_all(STDOUT_FILENO, header, (size_t)header_length) < 0) {
        error_writing();
        free(data);
        close(fd);
        return 1;
      }
    }

    size_t start = 0;
    size_t newline_count = 0;
    int ends_with_newline = 0;

    if (length > 0) {
      ends_with_newline = data[length - 1] == '\n';
      for (size_t j = 0; j < length; ++j) {
        if (data[j] == '\n')
          ++newline_count;
      }
    }

    size_t line_count = newline_count + (length > 0 && !ends_with_newline);
    if (line_count > 10) {
      size_t skip = line_count - 10;
      size_t seen = 0;
      for (size_t j = 0; j < length; ++j) {
        if (data[j] == '\n') {
          ++seen;
          if (seen == skip) {
            start = j + 1;
            break;
          }
        }
      }
    }

    if (length > start) {
      if (write_all(STDOUT_FILENO, data + start, length - start) < 0) {
        error_writing();
        free(data);
        close(fd);
        return 1;
      }
    }

    previous_ended_with_newline =
        length > 0 && data[length - 1] == '\n';
    previous_was_empty = length == 0;
    free(data);
    if (close(fd) < 0) {
      fprintf(stderr, "./tail: error closing '%s': %s\n", path, strerror(errno));
    }
    output_written = 1;
  }

  return 0;
}

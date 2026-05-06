#define FUSE_USE_VERSION 31

#include <assert.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fuse3/fuse.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct array_list {
  char **list;
  int length;
};

struct array_list *get_files_from_dir(const char *path) {
  struct dirent *de;
  DIR *dr = opendir(path);
  int i = 0;
  int maxsize = 256 * 200; // max filename size *200
  struct array_list *files;
  files->length = 0;
  files->list = malloc(maxsize);

  if (dr == NULL) {
    printf("Could not open current directory");
    return NULL;
  }

  while ((de = readdir(dr)) != NULL) {
    if (de->d_type != DT_REG)
      continue;
    if (i * sizeof(struct dirent) > maxsize) {
      char **extended_mem = realloc(files->list, maxsize * 2);
      if (extended_mem == NULL) {
        printf("Failed allocating mem");
        return NULL;
      }
      files->list = extended_mem;
      maxsize *= 2;
    }
    files->list[i] = de->d_name;
    i++;
  }
  files->length = i;
  closedir(dr);
  return files;
}

static void *procjsfs_init(struct fuse_conn_info *conn,
                           struct fuse_config *cfg) {
  (void)conn;
  cfg->kernel_cache = 1;

  return NULL;
}

static int procjsfs_getattr(const char *path, struct stat *stbuf,
                            struct fuse_file_info *fi) {
  (void)fi;
  int i;
  int res = -ENOENT;
  struct array_list *files = get_files_from_dir("/proc");
  memset(stbuf, 0, sizeof(struct stat));

  if (strcmp(path, "/") == 0) {
    stbuf->st_mode = S_IFDIR | 0755;
    stbuf->st_nlink = 2;
    res = 0;
  } else {
    for (i = 0; i < files->length; i++) {
      if (strcmp(path, files->list[i]) == 0) {
        stbuf->st_mode = S_IFREG | 0444;
        stbuf->st_nlink = 1;
        stbuf->st_size = 0;
        res = 0;
        break;
      }
    }
  }
  free(files->list);
  return res;
}

static int procjsfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
                            off_t offset, struct fuse_file_info *fi,
                            enum fuse_readdir_flags flags) {
  (void)offset;
  (void)fi;
  (void)flags;

  if (strcmp(path, "/") != 0)
    return -ENOENT;

  filler(buf, ".", NULL, 0, FUSE_FILL_DIR_PLUS);
  filler(buf, "..", NULL, 0, FUSE_FILL_DIR_PLUS);
  filler(buf, options.filename, NULL, 0, FUSE_FILL_DIR_PLUS);

  return 0;
}

static int procjsfs_open(const char *path, struct fuse_file_info *fi) {
  if (strcmp(path + 1, options.filename) != 0)
    return -ENOENT;

  if ((fi->flags & O_ACCMODE) != O_RDONLY)
    return -EACCES;

  return 0;
}

static int procjsfs_read(const char *path, char *buf, size_t size, off_t offset,
                         struct fuse_file_info *fi) {
  size_t len;
  (void)fi;
  if (strcmp(path + 1, options.filename) != 0)
    return -ENOENT;

  len = strlen(options.contents);
  if (offset < len) {
    if (offset + size > len)
      size = len - offset;
    memcpy(buf, options.contents + offset, size);
  } else
    size = 0;

  return size;
}

static const struct fuse_operations hello_oper = {
    .init = procjsfs_init,
    .getattr = procjsfs_getattr,
    .readdir = procjsfs_readdir,
    .open = procjsfs_open,
    .read = procjsfs_read,
};

static void show_help(const char *progname) {
  printf("usage: %s [options] <mountpoint>\n\n", progname);
  printf("File-system specific options:\n"
         "    --name=<s>          Name of the \"hello\" file\n"
         "                        (default: \"hello\")\n"
         "    --contents=<s>      Contents \"hello\" file\n"
         "                        (default \"Hello, World!\\n\")\n"
         "\n");
}

int main(int argc, char *argv[]) {
  int ret;
  struct fuse_args args = FUSE_ARGS_INIT(argc, argv);

  /* Set defaults -- we have to use strdup so that
     fuse_opt_parse can free the defaults if other
     values are specified */
  options.filename = strdup("hello");
  options.contents = strdup("Hello World!\n");

  /* Parse options */
  if (fuse_opt_parse(&args, &options, option_spec, NULL) == -1)
    return 1;

  /* When --help is specified, first print our own file-system
     specific help text, then signal fuse_main to show
     additional help (by adding `--help` to the options again)
     without usage: line (by setting argv[0] to the empty
     string) */
  if (options.show_help) {
    show_help(argv[0]);
    assert(fuse_opt_add_arg(&args, "--help") == 0);
    args.argv[0][0] = '\0';
  }

  ret = fuse_main(args.argc, args.argv, &hello_oper, NULL);
  fuse_opt_free_args(&args);
  return ret;
}

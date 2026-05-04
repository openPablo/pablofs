# pablofs

## env
```
sudo apt install libfuse3-dev
```

## Build
```
gcc procjsfs.c -o procjsfs `pkg-config fuse3 --cflags --libs`
```

## Test


```
mkdir -p /mnt/procjsfs
./procjsfs /mnt/procjsfs
ls /mnt/procjsfs
fusermount -u /mnt/procjsfs
```

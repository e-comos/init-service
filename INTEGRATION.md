# Filesystem and driver boot integration

The init service receives VGA, keyboard, ATA, and filesystem modules from
Multiboot2. Module command-line roles are `vga`, `kbd`, `ata`, and `fs`.
Init starts them in dependency order: VGA, keyboard, ATA, then filesystem.
ATA and filesystem startup messages are required before the shell is launched.

Build the init service, ECLib, EBTS, and all service modules with:

```sh
make
```

In this workspace, the filesystem source is `../Documents/fs`. Override
`FS_DIR` when it is located elsewhere. The build outputs are placed in
`build/`. To refresh the kernel's embedded init/EBTS payloads and stage all
Multiboot modules into its GRUB image directory, run:

```sh
make image-modules
```

The GRUB configuration loads each module with the role consumed by the kernel
module parser. The ATA service receives the ATA I/O capability; the filesystem
service uses the ATA IPC protocol and does not access hardware ports itself.

Filesystem IPC and ATA block IPC definitions are shared from
`ECLib/include/eclib/`.

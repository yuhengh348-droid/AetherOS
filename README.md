# AetherOS

AetherOS is an experimental, AI-oriented operating-system project.

## Project status

**Stage 0 — Development foundation.** The current code is a small C command-line prototype that runs on Linux/WSL. It is not a bootable operating system yet and does not replace the Linux kernel.

The first goal is to build a reliable C foundation, then add system services and AI integration in small, testable stages.

## Requirements

- Linux or WSL2
- GCC or Clang
- GNU Make

On Ubuntu / Debian in WSL:

```bash
sudo apt update
sudo apt install build-essential git
```

## Build and run

```bash
make
./build/aetheros
```

Available commands: `help`, `about`, `status`, `version`, `clear`, `exit`.

## Planned direction

1. C core and command interface
2. Hardware and system information layer
3. Service manager and process-management experiments
4. AI service client and model integration
5. Optional bootable Linux-based image, built on an existing Linux kernel

AI inference may use a separate local runtime or a remote model service; the OS core will remain primarily C.

## License

No license has been selected yet. All rights are reserved unless a license is added.

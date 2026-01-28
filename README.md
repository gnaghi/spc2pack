# spc2_pack

`spc2_pack` is a command-line utility that converts **SPC**, **RSN**, or multiple SPC files into a single **SPC2** file.

SPC files are dumps of the Super Nintendo (SNES) sound processor state, while RSN files are archives (typically RAR or 7z) containing multiple SPC tracks. The SPC2 format allows grouping multiple SPCs into a single container with metadata and integrity checks.

This tool is intended for developers and audio enthusiasts working with SNES music formats.

---

## Features

* Convert a single SPC file to SPC2
* Convert multiple SPC files into one SPC2 file
* Extract and process RSN archives automatically
* Supports external archive tools:

  * `unrar` for RAR-based RSN files
  * `7z` (7-Zip) for 7z-based RSN files
* Computes SHA-1 hashes for data integrity
* Simple, portable C codebase

---

## Requirements

### Runtime

* **unrar** or **7z** must be available in your `PATH` to process RSN files

### Build

* A C compiler compatible with **C99** (tested with GCC)
* `make`

---

## Source Files

* `spc2_pack.c` – main program logic and command-line handling
* `spc_load.c` – SPC file loading and parsing
* `spc2_write.c` – SPC2 file generation
* `sha1.c` – SHA-1 hash implementation
* `Makefile` – build configuration

---

## Building

### Linux

1. Install build tools (example for Debian/Ubuntu):

```sh
sudo apt install build-essential unrar p7zip-full
```

2. Build the program:

```sh
make
```

3. The resulting binary will be:

```sh
./spc2_pack
```

---

### Windows

You can build `spc2_pack` using **MinGW-w64** or **MSYS2**.

#### Using MSYS2 (recommended)

1. Install MSYS2 from [https://www.msys2.org/](https://www.msys2.org/)

2. Open an **MSYS2 MinGW64** shell and install dependencies:

```sh
pacman -S mingw-w64-x86_64-gcc make p7zip unrar
```

3. Build the program:

```sh
make
```

4. The generated executable will be:

```text
spc2_pack.exe
```

Make sure `unrar.exe` or `7z.exe` is available in your `PATH` at runtime.

---

## Usage

Typical usage patterns:

```sh
spc2_pack input.spc output.spc2
spc2_pack track1.spc track2.spc track3.spc output.spc2
spc2_pack album.rsn output.spc2
```

* When an RSN file is provided, the program will automatically extract SPC files using `unrar` or `7z`.
* Temporary extracted files are handled internally.

---

## Notes and Limitations

* RSN support relies entirely on external archive tools; malformed archives may fail to extract.
* Only SPC files are processed inside RSN archives.
* The tool is designed for batch conversion and does not play or render audio.

---

## License

This project is provided as-is. Refer to the source code headers for licensing details, if any.

---

## Author

SPC2 format by kevtris, packer by Marshallh, mods to packer by CaitSith2, RSN support & sorting by Gnaghi

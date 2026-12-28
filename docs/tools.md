# Tools

This document lists the command-line tools in this repository and how to use them. Each tool has its own section below.

## megextract

`megextract` gets one file, or every file, out of a MegaFile archive (`.meg`). Each invocation works on a single archive.

### Usage

```
megextract [-h] [-e ENTRY] [-o OUT_DIR] ARCHIVE
```

### Options

| Option | Description |
|-|-|
| `-h` | Display the help text and exit. |
| `-e ENTRY` | The entry to extract, as stored in the archive. If omitted, every entry is extracted. |
| `-o OUT_DIR` | The directory to write to. Defaults to the current directory. |
| `ARCHIVE` | The archive to extract from. |

### Examples

Extract a single entry into the current directory:
```
megextract -e "DATA\ART\SHIP.TGA" Zdata.meg
```

Extract all files of an archive, recreating its directory tree, into the `out` directory:
```
megextract -o out Zdata.meg
```

### Behaviour

Entry names are found case- and separator-insensitively: `-e data/art/ship.tga` finds the entry stored as `DATA\ART\SHIP.TGA`.

When extracting a single entry, the first entry in archive index order with a matching name is extracted. When extracting all files, every entry is written, so entries that share a name overwrite each other in index order, leaving the last entry's bytes.

An entry that escapes the output directory — an absolute path, or a `..` component in its name — causes the whole archive to be refused before anything is written, so no files are created at all.

A payload that runs past the end of the archive is refused when the archive is opened, before the tool looks at any entry, so it also writes nothing. This is reported as `error: invalid format`, without naming the entry.

The tool exits with code 0 on success, and with code 1 on any error, printing `error: <message>` to stderr. Extracted paths are printed to stdout, one path per line, in archive index order.

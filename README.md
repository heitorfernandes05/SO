# TP-SO

Document indexing service implemented in C for the Operating Systems project.
The project provides a FIFO-based client/server application that keeps document
metadata in memory with an LRU cache and persists metadata in `data/metadata.txt`.

## Requirements

- GCC
- Make
- GLib 2.0 development headers and library
- POSIX-compatible system with support for named pipes, `fork`, `pipe`, and
  `exec`

On Debian/Ubuntu-based systems, the GLib dependency is usually available with:

```sh
sudo apt install libglib2.0-dev
```

## Build

```sh
make
```

This creates two executables in the project root:

- `dserver`
- `dclient`

To remove build artifacts and FIFOs:

```sh
make clean
```

## Running

Start the server first:

```sh
./dserver <document_folder> <cache_size>
```

Example using the included dataset:

```sh
./dserver data/DatasetTest/Gdataset 100
```

In another terminal, send requests with the client:

```sh
./dclient -a "title" "authors" "year" "path"
./dclient -c <id>
./dclient -d <id>
./dclient -l <id> <keyword>
./dclient -s <keyword> [num_procs]
./dclient -f
```

## Client Commands

| Command | Description |
| --- | --- |
| `-a "title" "authors" "year" "path"` | Adds a document to the index. |
| `-c <id>` | Shows metadata for a document. If needed, the server tries to load it from `data/metadata.txt`. |
| `-d <id>` | Removes a document from the cache and metadata file. |
| `-l <id> <keyword>` | Counts lines in the selected document that contain `keyword`. |
| `-s <keyword> [num_procs]` | Searches cached documents for `keyword` using one or more child processes. |
| `-f` | Stops the server and saves cached metadata to disk. |

## Dataset Import

The repository includes a helper script for importing the Gutenberg test
dataset metadata through the client:

```sh
./data/DatasetTest/addGdatasetMetadata.sh \
  data/DatasetTest/Gcatalog.tsv \
  data/DatasetTest/Gdataset
```

Run the server before executing this script. The script reads
`data/DatasetTest/Gcatalog.tsv`, checks that each document exists in the
dataset folder, and calls `dclient -a` for each valid entry.

## Metadata Format

Metadata is stored in `data/metadata.txt` as tab-separated lines:

```text
id<TAB>title<TAB>authors<TAB>year<TAB>filename
```

When the server starts, it reads this file and loads up to `<cache_size>`
entries into memory. Stored filenames are resolved relative to the
`<document_folder>` passed to `dserver`.

## Project Layout

```text
include/
  client/        client headers
  common/        shared helpers
  server/        server headers
src/
  client/        client implementation
  common/        shared implementation
  server/        server implementation
data/
  DatasetTest/   test catalog and documents
  metadata.txt   persisted metadata
Makefile
```

## Example Session

Terminal 1:

```sh
make
./dserver data/DatasetTest/Gdataset 100
```

Terminal 2:

```sh
./dclient -a "The King James Bible" "Unknown" "2011" "data/DatasetTest/Gdataset/10.txt"
./dclient -c 1
./dclient -l 1 God
./dclient -s God 4
./dclient -f
```

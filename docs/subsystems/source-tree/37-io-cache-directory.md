# IO cache directory — the schema stamp, the use stamp, and pruning by age and by one shared budget

`src/IO/CacheDirectory.{hpp,cpp}`, tests `src/Testing/test_IOCacheDirectory.cpp`. Added 2026-12-20 for the engine item
`renderer-cache-pruning` (owner decisions of 2026-12-19, below).

## Why

A disk cache keyed by content never invalidates an entry by itself: when the key scheme changes, the old files are not
wrong, they are ORPHANED (their names are never produced again), and nothing ever opens them to find out. A cache whose
inputs keep changing (edited textures, regenerated shaders) also grows without end. On the engine's workstation, the key
change of `Hash::FNV1a()` (unsigned octets, 2026-12-19) left 3 143 unreachable texture entries, 6.8 GB.

The base gives the three generic pieces; each cache of a consumer decides its schema text, and its owner calls the
pruning.

## The contract

| Function | What it does | Thread |
|---|---|---|
| `ensureCacheSchema(directory, schema)` | Creates the directory if missing. If its stamp file (`.cache-schema`) holds exactly `schema`: `Kept`. Otherwise (no stamp, another schema, an unreadable or oversized stamp) it removes EVERY entry of the directory, sub-directories and symbolic links included (a link is removed itself, never followed), then writes the stamp: `Cleared`. `Failed` when the directory cannot be created or listed completely, an entry cannot be removed (logged), or the stamp cannot be written. | Call it before anything reads the cache. Not concurrently with a writer of the same directory. |
| `touchCacheEntry(file)` | Sets the file's modification time to now: "used now". A missing file is `false`, without a log (another process may have pruned it). | Any thread. |
| `pruneCacheDirectories(directories, policy, now, stopToken)` | Walks every directory recursively and returns a `CachePruneReport`. 1. **Age**: every file whose time is older than `now − maxUnusedAge` is removed, whatever the total. 2. **Budget**: if the walk was complete and the remaining total exceeds `maxTotalBytes`, the least recently used files go first, ACROSS all the directories (one shared budget), until the total fits. | Any thread; designed for a background thread of the consumer. |

- **Refusals**: an empty directory, and a schema that is empty, longer than 256 bytes or holds a line break, are refused
  (`Failed`, logged). A missing directory in the pruning list is skipped.
- **The time is the use**: a cache marks a hit with `touchCacheEntry()`, a store writes a fresh file. Never the access
  time (`noatime` and `relatime` mounts make it worthless).
- **A file used during the pruning stays**: the time of each candidate is read again right before its removal, and a
  file touched since the walk is kept (`skippedInUse`). A file another process removed meanwhile counts as gone. A
  removal the system refuses (Windows: a file open without delete sharing) is logged and counted (`failedRemovals`),
  never retried in a loop.
- **Not entries**: the stamp files and symbolic links are neither counted nor removed, and the walk never enters a
  linked directory.
- **Bounds**: at most `MaxPrunedCacheEntries` (1 000 000) files are listed. A walk that hits that bound, or fails, makes
  the report incomplete (`completed == false`). The age rule still applies to what was seen, the budget rule does not
  (an unknown total cannot be brought under a budget). An age above about 100 years counts as no limit (the file clock's
  range). `maxTotalBytes == 0` and `maxUnusedAge == 0` mean no limit; both zero only counts.
- **Stop**: the stop token is checked before each directory, at each walked entry and before each removal; a stopped
  call returns at once, `completed == false`.
- **Ties**: two files with the same time are ordered by path, so two runs over the same files remove the same ones.

## The owner's decisions (2026-12-19, engine item `renderer-cache-pruning`)

- A schema stamp, plus LRU, plus an age limit ("Tampon + LRU + âge"). Defaults: 10 GiB and 30 days. Unity's GI cache
  has one size cap; Unreal Engine 5's local DDC deletes what has gone unused for a set number of days (the
  `UnusedFileAge` of its cache settings).
- The mechanism lives in the base ("Primitive dans la base"); the engine's caches use it, each with its own schema.
- One budget shared by every directory ("Un budget commun"), not one per cache.
- No stamp or a wrong stamp clears the directory ("Tout vider"). The first start with the stamp clears every existing
  cache once, which frees the orphans at once.

## Tests

`IOCacheDirectory.*` (8 tests) and `IOCacheDirectoryLinks.*` (2):
- the stamp: written, then kept;
- a schema change clears files and sub-directories, never a file outside;
- the refusals (5, each logged);
- touch;
- the age rule across sub-directories (the stamp is never an entry);
- the shared budget with interleaved ages over two directories;
- no limit only counts;
- an early stop removes nothing;
- links (a fixture holding a link to a file and one to a directory, both outside the cache): a schema change removes
  the links, never their targets; the pruning neither follows nor removes them.

On a system that refuses symbolic links (Windows without the privilege), the fixture skips its two tests.

## References

- Engine item `renderer-cache-pruning`, and the engine's renderer caches (`TextureCache`, `ShaderManager`).
- Source-tree doc 35 (`IO::FileLock`), `IO.hpp`'s `forEachDirectoryEntry()` (the walk, which never throws).

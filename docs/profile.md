# Profile & Resource Identity (`src/profile.blood`)

## Purpose

Defines engine-wide game-profile discrimination and canonical Odyssey resource identity normalization used across the VFS, format parsers, and CLI.

## Types & Constants

- `GameProfile`: `Kotor1 | Kotor2`. Passed into format parsers whose binary layouts differ between games (such as MDL trimesh header offsets).
- `RES_*` (`u16` constants): Canonical Aurora/Odyssey numeric resource type IDs (`RES_MDL = 2002`, `RES_MDX = 3008`, `RES_TPC = 3007`, `RES_TGA = 3`, `RES_ARE = 2012`, `RES_GIT = 2023`, `RES_IFO = 2014`, `RES_WOK = 2016`, `RES_2DA = 2017`, `RES_LYT = 3000`, `RES_VIS = 3001`, `RES_UTP = 2044`, `RES_UTD = 2042`, `RES_DLG = 2029`, `RES_UTI = 2025`, `RES_LTR = 2036`, `RES_GUI = 2047` [Odyssey `gui.bif` ID, with `RES_GUI_ALT = 2048` fallback], `RES_JRL = 2056`, `RES_NCS = 2010`, etc.).

## Normalization Functions

- `ascii_lower(s: str) -> str`: Lowercases ASCII bytes `A..Z` without altering other bytes. Used everywhere for case-insensitive Odyssey filenames and `ResRef` keys.
- `read_resref_bytes(raw: [u8]) -> str`: Reads a NUL-terminated fixed-width byte slice (typically 16 or 32 bytes in binary headers), strips non-printable bytes, and normalizes to lowercase ASCII.
- `res_type_ext(res_type: u16) -> str` and `ext_to_res_type(ext: str) -> Option<u16>`: Bidirectional mapping between numeric resource type IDs and lowercase file extensions.
- `res_key(resref: str, res_type: u16) -> str`: Formats the canonical VFS map key `"<resref>.<ext>"`.

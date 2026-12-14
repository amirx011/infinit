# Infinit Lab — Myket listing requirements

The Myket developer panel is only visible to the owner, so its current field
limits were not read in this pass. The owner waived the requirement to match
the panel exactly: the instruction was to produce the icon and a new mobile
screenshot set that can be uploaded as they are.

## What was produced, and why

| Field | Produced | Notes |
|---|---|---|
| Screenshots | 1080 × 1920, PNG, 8 Persian + 6 English | 9:16, the shape every phone store accepts; no text touches the edges, so a crop to 4:3 or 1:1 still keeps the phone and part of the caption. |
| App icon | 512 × 512 and 1024 × 1024, PNG | Square, opaque black background, no rounded corners baked in (the launcher rounds it). |
| Cover / social preview | 1280 × 640, PNG | Also used as the GitHub social preview. |

If the panel asks for something else, the sizes come from one script
(`scripts/common/make_store_assets.py`) and can be re-exported at the requested size;
no manual retouching is needed.

## Listing text limits (assumed, not verified)

| Field | Text |
|---|---|
| Short description | first line of `listing-fa.txt`, about 70 Persian characters |
| Full description | `listing-fa.txt`, about 3,000 characters |
| What's new | section in `listing-fa.md` |

These are inside the limits Myket has used historically. If the panel shows a
different ceiling, trim the *What it solves* list first; the honesty and
offline paragraphs should stay.

## Not verified here

- The exact field-by-field limits of the current Myket panel.
- Whether the published APK is the redesigned build: no APK was rebuilt in
  this pass at the owner's request.

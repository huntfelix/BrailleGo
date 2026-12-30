# BrailleGo! website

The website for BrailleGo!, an affordable, open-source Braille printer built by Hunt Robotics for WRO 2026 (Future Innovators).

Live site: https://huntfelix.github.io/BrailleGoWebsite/
Build files and instructions: in the `Files/` folder (coming soon)

## What's in this repo

- `docs/` – the website (GitHub Pages publishes this folder)
  - `index.html` – the home page
  - `stories.html` – contributor stories page (stories come from `stories.json`)
  - `licence.html` – plain-English summary of the licences
  - `style.css`, `script.js` – styles and scripts
  - `assets/` – images, logos and story photos
- `Files/` – the printer's build files (CAD, electronics, firmware, build guide)

## Publishing a contributor story

Contributors can't post directly. They send a build report by email (the "Submit a build report" button on the Stories page emails both of us with a template). To publish one you've approved:

1. Make sure they said **yes** to publishing in their email.
2. Resize their photos to about 1200 px wide and upload them to `docs/assets/stories/`, for example `docs/assets/stories/2026-12-school-library-1.jpg`.
3. Add an entry to `docs/stories.json`. Stories are shown newest first, by `date`.

```json
[
  {
    "title": "A BrailleGo! for our school library",
    "date": "2026-12-01",
    "author": "Sam Taylor",
    "location": "Bristol, UK",
    "tags": ["Build", "Firmware"],
    "body": [
      "First paragraph of the story.",
      "Second paragraph."
    ],
    "photos": [
      { "src": "assets/stories/2026-12-school-library-1.jpg", "alt": "Describe what the photo shows" }
    ],
    "link": "https://github.com/someone/their-fork",
    "linkText": "See their build log"
  }
]
```

`tags`, `photos`, `link` and `linkText` are optional, and up to four photos are shown. Separate stories with a comma. Check the file is valid JSON (for example at jsonlint.com) before committing, or the page will show "No stories yet".

## Publishing

Settings → Pages → Source: "Deploy from a branch", Branch: `main`, folder `/docs`.
Every push to `main` updates the live site within a minute or two.

## Licence

The website (`docs/`) and the printer files (`Files/`) use different licences. See `docs/licence.html` for a plain-English summary, and `Files/README.md` for the printer files.

| What | Licence |
|------|---------|
| Website code (`docs/*.html`, `docs/style.css`, `docs/script.js`) | [MIT](LICENSE) |
| Website text and project photos in `docs/assets/img/` (except `team.jpg`) | [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt) |

**Not covered by either licence:** the Hunt Robotics, WRO, STEMpura and RNIB logos in `docs/assets/logos/`, the BrailleGo! and Hunt Robotics names, the quotes in "What people say", and the team photo (`docs/assets/img/team.jpg`). They belong to their respective owners.

Copyright © 2026 Tom Hunt and Felix Hunt (Hunt Robotics).

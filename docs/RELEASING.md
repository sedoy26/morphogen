# Releasing

1. `tests/run.sh` passes, on the commit to release.
2. The version is in `CHANGELOG.md` and the README's install line. If a page or a picture changed: `./build.sh --host`, then `python3 tools/media.py` (its table MEASURED holds each world's speed on a real FM-1: the clips show no more). If the cheat sheet changed, print it to `app/site/cheatsheet.pdf` from the built site, one page.
3. On a real FM-1, with the release build (`./build.sh --release X.Y.Z`):
   - it installs over M-VAVE's V15 and over another firmware;
   - the update screen grows from a bare island at 0 % to all its branches at 100 %, and the same picture grows at power-on; with the cable pulled mid-way it says USB LOST, and goes on when it is back;
   - another firmware installs over it, and so does V15;
   - every scene plays, and SEL + GLO shows no drops that weren't there before;
   - a session saved with the version before still loads.
4. Tag and push: `git tag vX.Y.Z && git push origin vX.Y.Z`. GitHub builds the package, tests it, signs it and publishes the release.
5. `tools/publish_site.sh X.Y.Z` puts the signed package on the site.
6. The Firmware Hub picks the release up by itself within three hours. Its card's text is `fmhub.json`, its picture `docs/card.png`.

## The first time

- Push `master` and make it the default branch. In the repository's settings, Pages serves the `gh-pages` branch (after step 5).
- Submit the firmware at [thefirmwarehub.com/submit](https://thefirmwarehub.com/submit/): MORPHOGEN, identity `FM-1_617`, MPL-2.0. Open the link in the mail it sends, add the code it gives as `"verify"` in `fmhub.json`, and push.

A version below 1.0 gets a beta tag on the hub.

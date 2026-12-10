# Portrait, title and voice assets

| To change | Source and build step |
| --- | --- |
| Barrel portrait, menu face and startup silhouette | Run `/usr/bin/python3 tools/prepare-krusha-portrait.py YOUR_SQUARE_RGBA.png`, then rebuild. The converter derives the 64×64 portrait and replaces Krusha’s silhouette in the six-head lineup. Its optional `--gray` also changes the identity color read from that lineup. |
| Shout counter portrait | Edit `krusha/hud/krusha-shout-source.png`. The build reduces its content to 48×48 inside the native 64×64 sprite and encodes both texture halves. |
| Intro credit and expansion title logo | Edit the source PNGs in `intro/`. The builder prepares the game textures and places them in the existing intro and title slots. |
| Primitive Roar recording | Run `./tools/setup-vadpcm.sh`, then `/usr/bin/python3 build/prepare_scream.py YOUR_STEREO.wav` and rebuild. Regeneration uses FFmpeg and the VADPCM encoder. An ordinary build uses the committed recording, encoded stream and codebook. |

## Adventure model

The build reconstructs the two Adventure Krusha actors and their texture bank from your clean USA ROM and `krusha/adventure-model.vcdiff`. The delta source is the native Multiplayer Krusha actor followed by the ten stock textures listed in `STOCK_TEXTURES`. The target begins with 23 big-endian 32-bit entry lengths, followed by those entries in order. The normal and mirrored actors occupy table 29 entries 255 and 256. Multiplayer continues to use the original table 5 actor at 0xDA. [Bank builder](../build/adventure_model.py) · [Extract and preview the models](../tools/model-workshop/README.md)

Each portrait and the voice payload has provenance or checksum metadata beside the source. When supplying replacement media, document its author and applicable terms. [License scope](../LICENSE.md)

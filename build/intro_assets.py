"""Native-size intro textures, derived without redrawing the supplied artwork."""
from pathlib import Path
from PIL import Image
from mirror_assets import read_file


def prepare(rom):
    assets = Path('assets/intro')
    # Keep every pixel of the author's 99x79 pixel-art logo. Pad to a
    # four-texel row boundary for RGBA16; render at one native pixel per texel.
    arth = Image.open(assets / 'arthan-source.png').convert('RGBA')
    assert arth.size == (99, 79)
    padded = Image.new('RGBA', (100, 80))
    padded.paste(arth, (0, 0))
    padded.save('bin/Arthan.png')

    # Extract the clean vanilla logo from the supplied USA ROM. The upstream
    # Title.png has the old banner painted across its lower-left corner.
    data = read_file(Path(rom).read_bytes(), 14, 44)
    assert len(data) == 224 * 128 * 2
    pixels = []
    for pos in range(0, len(data), 2):
        value = int.from_bytes(data[pos:pos+2], 'big')
        pixels.append(((value >> 11) * 255 // 31,
                       ((value >> 6) & 31) * 255 // 31,
                       ((value >> 1) & 31) * 255 // 31, 255 * (value & 1)))
    vanilla = Image.new('RGBA', (224, 128))
    vanilla.putdata(pixels)
    # Put all 16 spare rows below the vanilla logo for the taller wordmark.
    # krushaIntroTitle moves the combined image down eight texels to match.
    title = Image.new('RGBA', (224, 144))
    title.paste(vanilla, (0, 0))
    expansion = Image.open(assets / 'expansion-source.png').convert('RGBA')
    # Even dimensions on the fine grid keep the inset centered on both axes.
    grid = 40
    height = round(41.65 * grid)
    width = 2 * round(height * expansion.width / (2 * expansion.height))
    inset = expansion.resize((width, height), Image.Resampling.LANCZOS)
    patch = Image.new('RGBA', (125 * grid, 48 * grid))
    patch.alpha_composite(inset, ((patch.width - width) // 2, (patch.height - height) // 2))
    title.alpha_composite(patch.resize((125, 48), Image.Resampling.LANCZOS), (10, 89))
    # The ROM's RGBA5551 has binary alpha. Explicit coverage threshold avoids
    # turning faint resampling fringes into opaque dark speckles.
    title.putalpha(title.getchannel('A').point(lambda a: 255 if a >= 128 else 0))
    title.save('bin/ExpansionTitle.png')

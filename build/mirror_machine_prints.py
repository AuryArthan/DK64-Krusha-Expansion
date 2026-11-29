"""Mirror variants of the mine dial and power shed's three written frames."""
import struct

BANK = 236


def mine_dial(raw):
    pixels = struct.unpack('>2048H', raw)
    result = list(pixels)
    # The illuminated gauge curves above the lettering. Use the first row
    # below its rim in each column as the baseline when reflecting each word.
    rim = (9, 10, 10, 10, 11, 11, 11, 11, 12, 12, 12, 12, 13, 13, 13, 13,
           13, 13, 13, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14)
    for left, right in ((1, 28), (36, 62)):
        for x in range(left, right + 1):
            source_x = left + right - x
            top = rim[min(x, 63-x)]
            source_top = rim[min(source_x, 63-source_x)]
            for y in range(top, 32):
                source_y = source_top + round((y-top) * (31-source_top) / (31-top))
                result[y*64+x] = pixels[source_y*64+source_x]
    return struct.pack('>2048H', *result)


def payloads(rom, read):
    images = [mine_dial(read(rom, 7, i)) for i in (0x151, *range(0x156, 0x15B))]
    for i in range(0x23B, 0x23E):
        rows = struct.iter_unpack('>48H', read(rom, 7, i))
        image = b''.join(struct.pack('>48H', *row[::-1]) for row in rows)
        assert len(image) == 48 * 42 * 2
        images.append(image)
    return images

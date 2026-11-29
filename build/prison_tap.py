"""Build the shorter prison impact from DK64 USA's native metal tap (SFX 0x8B)."""
from hashlib import sha256

SOURCE = 0x1B33FB8
DESTINATION = 0x2118000
FRAME_BYTES = 9  # 16 PCM samples per complete VADPCM frame

# Retain the attack and tail. The joins match similar waveform phases
# and predictor histories in the ringing portion of this particular sample.
# 240/362 of the source at -4 semitones yields 1.20x the old playback speed.
KEEP = ((0, 29), (48, 98), (111, 159), (170, 195), (209, 213), (228, 257), (272, 287), (310, 344), (356, 362))


def append_prison_tap(rom):
    with open(rom, 'r+b') as stream:
        stream.seek(SOURCE)
        original = stream.read(362 * FRAME_BYTES)
        if sha256(original).hexdigest() != '68bdb9e427281178c3d8891ce39ba8655df1d05153b670ea8ad12c948c8400b8':
            raise ValueError('Unexpected DK64 metal tap waveform')
        tap = b''.join(original[a * FRAME_BYTES:b * FRAME_BYTES] for a, b in KEEP)
        assert len(tap) == 240 * FRAME_BYTES
        if stream.seek(0, 2) > DESTINATION:
            raise ValueError('Prison tap overlaps the preceding audio asset')
        stream.seek(DESTINATION)
        stream.write(tap)
        stream.write(bytes(0x800))  # Native audio DMA cache can read beyond the tail.

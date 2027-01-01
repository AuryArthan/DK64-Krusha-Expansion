"""Shared USA fairy refill effect edit for the ROM and Rekongpiled."""

# In 806874EC only, t0 holds the real actor type and t1 starts at type - 2.
# The original jump table at 80759B80 has only five slots. Do not index past
# it or change the table's neighbour. The two native cases set a1 to 15 for
# DK/Tiny and 13 for Diddy/Lanky/Chunky. Krusha's own point 13 is at his head.
# Keep the original bounds failure, point lookup and star loop.
STAR_EDITS = {
    # address: (expected USA instruction, replacement)
    0x80687570: (0x2D210005, 0x2D210006),  # sltiu at,t1,6  (actor types 2..7)
    0x80687584: (0x3C018076, 0x24010002),  # li at,2
    0x80687588: (0x00290821, 0x11010003),  # beq t0,at,80687598  (DK)
    0x8068758C: (0x8C299B80, 0x24010005),  # li at,5  (delay slot)
    0x80687590: (0x01200008, 0x15010003),  # bne t0,at,806875A0  (all except Tiny)
}


def star_word(pc, stock):
    expected, replacement = STAR_EDITS[pc]
    if stock != expected:
        raise ValueError(f"Unexpected USA fairy star instruction at {pc:08X}: {stock:08X}")
    return replacement


def patch_rom(fh):
    for pc in STAR_EDITS:
        fh.seek(pc - 0x805FB300)
        word = star_word(pc, int.from_bytes(fh.read(4), 'big'))
        fh.seek(-4, 1)
        fh.write(word.to_bytes(4, 'big'))

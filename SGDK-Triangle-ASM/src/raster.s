/*
 * Optimized software triangle rasterizer for the Sega Genesis (68000).
 *
 * void asm_rasterize(const s32 *params)
 *
 * params layout (8 longs):
 *   0: ax  1: ay
 *   2: bx  3: by
 *   4: cx  5: cy
 *   6: color (0..15)
 *   7: tileData base pointer
 *
 * Strategy: the three edge functions are affine in (x, y), so instead of
 * recomputing them with multiplies for every pixel we compute their value at
 * the start of each scanline and then step them by a constant delta per pixel.
 * This removes six 16x16 multiplies per shaded pixel compared to the reference
 * C implementation.
 *
 * Frame layout (offsets from %sp, 68 bytes):
 *   0 ax   4 ay   8 bx  12 by  16 cx  20 cy  24 color
 *  28 dw0 32 dw1 36 dw2
 *  40 minX 44 maxX 48 minY 52 maxY
 *  56 area 60 signmask 64 y
 */

        .text
        .globl  asm_rasterize
        .even

asm_rasterize:
        movea.l 4(%sp),%a0
        movem.l %d2-%d7/%a2-%a6,-(%sp)
        suba.l  #68,%sp

        movem.l (%a0),%d0-%d7
        move.l  %d0,0(%sp)
        move.l  %d1,4(%sp)
        move.l  %d2,8(%sp)
        move.l  %d3,12(%sp)
        move.l  %d4,16(%sp)
        move.l  %d5,20(%sp)
        move.l  %d6,24(%sp)
        movea.l %d7,%a2

        /* area = edge(a,b,c) = (cx-ax)*(by-ay) - (cy-ay)*(bx-ax) */
        move.l  16(%sp),%d0
        sub.l   0(%sp),%d0
        move.l  12(%sp),%d1
        sub.l   4(%sp),%d1
        muls.w  %d1,%d0
        move.l  20(%sp),%d1
        sub.l   4(%sp),%d1
        move.l  8(%sp),%d2
        sub.l   0(%sp),%d2
        muls.w  %d2,%d1
        sub.l   %d1,%d0
        move.l  %d0,56(%sp)
        tst.l   %d0
        beq     L_r_done

        /* minX */
        move.l  0(%sp),%d0
        move.l  8(%sp),%d1
        cmp.l   %d1,%d0
        ble     L_r_minx_b
        move.l  %d1,%d0
L_r_minx_b:
        move.l  16(%sp),%d1
        cmp.l   %d1,%d0
        ble     L_r_minx_c
        move.l  %d1,%d0
L_r_minx_c:
        tst.l   %d0
        bge     L_r_minx_ok
        moveq   #0,%d0
L_r_minx_ok:
        move.l  %d0,40(%sp)

        /* maxX */
        move.l  0(%sp),%d0
        move.l  8(%sp),%d1
        cmp.l   %d1,%d0
        bge     L_r_maxx_b
        move.l  %d1,%d0
L_r_maxx_b:
        move.l  16(%sp),%d1
        cmp.l   %d1,%d0
        bge     L_r_maxx_c
        move.l  %d1,%d0
L_r_maxx_c:
        cmpi.l  #319,%d0
        ble     L_r_maxx_ok
        move.l  #319,%d0
L_r_maxx_ok:
        move.l  %d0,44(%sp)

        /* minY */
        move.l  4(%sp),%d0
        move.l  12(%sp),%d1
        cmp.l   %d1,%d0
        ble     L_r_miny_b
        move.l  %d1,%d0
L_r_miny_b:
        move.l  20(%sp),%d1
        cmp.l   %d1,%d0
        ble     L_r_miny_c
        move.l  %d1,%d0
L_r_miny_c:
        tst.l   %d0
        bge     L_r_miny_ok
        moveq   #0,%d0
L_r_miny_ok:
        move.l  %d0,48(%sp)

        /* maxY */
        move.l  4(%sp),%d0
        move.l  12(%sp),%d1
        cmp.l   %d1,%d0
        bge     L_r_maxy_b
        move.l  %d1,%d0
L_r_maxy_b:
        move.l  20(%sp),%d1
        cmp.l   %d1,%d0
        bge     L_r_maxy_c
        move.l  %d1,%d0
L_r_maxy_c:
        cmpi.l  #223,%d0
        ble     L_r_maxy_ok
        move.l  #223,%d0
L_r_maxy_ok:
        move.l  %d0,52(%sp)

        /* empty bounds? */
        move.l  48(%sp),%d0
        cmp.l   52(%sp),%d0
        bgt     L_r_done
        move.l  40(%sp),%d0
        cmp.l   44(%sp),%d0
        bgt     L_r_done

        /* edge deltas per +1 x */
        move.l  20(%sp),%d0
        sub.l   12(%sp),%d0
        move.l  %d0,28(%sp)
        move.l  4(%sp),%d0
        sub.l   20(%sp),%d0
        move.l  %d0,32(%sp)
        move.l  12(%sp),%d0
        sub.l   4(%sp),%d0
        move.l  %d0,36(%sp)

        /* normalise orientation so inside means all w >= 0 */
        clr.l   60(%sp)
        move.l  56(%sp),%d0
        bgt     L_r_sign_done
        move.l  #-1,60(%sp)
        neg.l   28(%sp)
        neg.l   32(%sp)
        neg.l   36(%sp)
L_r_sign_done:

        move.l  24(%sp),%d5
        move.l  44(%sp),%d6
        move.l  48(%sp),%d0
        move.l  %d0,64(%sp)

L_r_yloop:
        /* a0 = tileData + (y>>3)*1280 + (y&7)*4 + (minX>>3)*32 */
        move.l  64(%sp),%d7
        move.l  %d7,%d0
        lsr.l   #3,%d0
        mulu.w  #1280,%d0
        move.l  %d7,%d1
        andi.l  #7,%d1
        lsl.l   #2,%d1
        add.l   %d1,%d0
        movea.l %a2,%a0
        adda.l  %d0,%a0
        move.l  40(%sp),%d1
        move.l  %d1,%d2
        lsr.l   #3,%d2
        lsl.l   #5,%d2
        adda.l  %d2,%a0
        andi.l  #7,%d1
        move.l  %d1,%d4

        /* w0 at (minX, y) */
        move.l  40(%sp),%d0
        sub.l   8(%sp),%d0
        move.l  20(%sp),%d1
        sub.l   12(%sp),%d1
        muls.w  %d1,%d0
        move.l  64(%sp),%d1
        sub.l   12(%sp),%d1
        move.l  16(%sp),%d2
        sub.l   8(%sp),%d2
        muls.w  %d2,%d1
        sub.l   %d1,%d0
        move.l  %d0,%d3

        /* w1 at (minX, y) */
        move.l  40(%sp),%d0
        sub.l   16(%sp),%d0
        move.l  4(%sp),%d1
        sub.l   20(%sp),%d1
        muls.w  %d1,%d0
        move.l  64(%sp),%d1
        sub.l   20(%sp),%d1
        move.l  0(%sp),%d2
        sub.l   16(%sp),%d2
        muls.w  %d2,%d1
        sub.l   %d1,%d0

        /* w2 = area - w0 - w1 */
        move.l  %d0,%d1
        move.l  %d3,%d0
        move.l  56(%sp),%d2
        sub.l   %d0,%d2
        sub.l   %d1,%d2

        move.l  60(%sp),%d7
        beq     L_r_nonorm
        neg.l   %d0
        neg.l   %d1
        neg.l   %d2
L_r_nonorm:
        move.l  40(%sp),%d3

L_r_pixel:
        tst.l   %d0
        blt     L_r_next
        tst.l   %d1
        blt     L_r_next
        tst.l   %d2
        blt     L_r_next

        /* a1 = tile byte, index = px>>1 */
        move.l  %d4,%d7
        lsr.l   #1,%d7
        movea.l %a0,%a1
        adda.l  %d7,%a1
        btst    #0,%d4
        bne     L_r_odd
        move.l  %d5,%d7
        lsl.w   #4,%d7
        andi.b  #0x0F,(%a1)
        or.b    %d7,(%a1)
        bra     L_r_next
L_r_odd:
        andi.b  #0xF0,(%a1)
        or.b    %d5,(%a1)

L_r_next:
        add.l   28(%sp),%d0
        add.l   32(%sp),%d1
        add.l   36(%sp),%d2
        addq.l  #1,%d3
        addq.l  #1,%d4
        cmp.l   %d6,%d3
        bgt     L_r_endscan
        cmpi.l  #8,%d4
        blt     L_r_pixel
        moveq   #0,%d4
        lea     32(%a0),%a0
        bra     L_r_pixel

L_r_endscan:
        move.l  64(%sp),%d0
        addq.l  #1,%d0
        move.l  %d0,64(%sp)
        cmp.l   52(%sp),%d0
        ble     L_r_yloop

L_r_done:
        adda.l  #68,%sp
        movem.l (%sp)+,%d2-%d7/%a2-%a6
        rts

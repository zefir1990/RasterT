        .text
        .globl  asm_rasterize
        .even

asm_rasterize:
        movea.l 4(%sp),%a0
        movem.l %d2-%d7/%a2-%a6,-(%sp)
        suba.l  #128,%sp
        move.l  %sp,%a4

        movem.l (%a0),%d0-%d7
        move.l  %d0,0(%sp)
        move.l  %d1,4(%sp)
        move.l  %d2,8(%sp)
        move.l  %d3,12(%sp)
        move.l  %d4,16(%sp)
        move.l  %d5,20(%sp)
        move.l  %d6,24(%sp)
        movea.l %d7,%a2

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
        cmpi.l  #135,%d0
        ble     L_r_maxy_ok
        move.l  #135,%d0
L_r_maxy_ok:
        move.l  %d0,52(%sp)

        move.l  48(%sp),%d0
        cmp.l   52(%sp),%d0
        bgt     L_r_done
        move.l  40(%sp),%d0
        cmp.l   44(%sp),%d0
        bgt     L_r_done

        move.l  20(%sp),%d0
        sub.l   12(%sp),%d0
        move.l  %d0,28(%sp)
        move.l  4(%sp),%d0
        sub.l   20(%sp),%d0
        move.l  %d0,32(%sp)
        move.l  12(%sp),%d0
        sub.l   4(%sp),%d0
        move.l  %d0,36(%sp)

        clr.l   60(%sp)
        move.l  56(%sp),%d0
        bgt     L_r_sign_pos
        move.l  #-1,60(%sp)
        neg.l   %d0
        neg.l   28(%sp)
        neg.l   32(%sp)
        neg.l   36(%sp)
L_r_sign_pos:
        move.l  %d0,56(%sp)

        move.l  24(%sp),%d5
        move.l  %d5,%d7
        lsl.l   #4,%d7
        or.l    %d7,%d5
        move.l  %d5,%d7
        lsl.l   #8,%d7
        or.l    %d7,%d5
        move.l  %d5,%d7
        swap    %d7
        or.l    %d7,%d5
        move.l  %d5,96(%sp)

        lea     L_mask_table(%pc),%a3
        move.l  44(%sp),%d6
        move.l  48(%sp),%d0
        move.l  %d0,64(%sp)

        move.l  40(%sp),%d0
        sub.l   8(%sp),%d0
        move.l  20(%sp),%d1
        sub.l   12(%sp),%d1
        muls.w  %d1,%d0
        move.l  48(%sp),%d1
        sub.l   12(%sp),%d1
        move.l  16(%sp),%d2
        sub.l   8(%sp),%d2
        muls.w  %d2,%d1
        sub.l   %d1,%d0
        move.l  %d0,%d3

        move.l  40(%sp),%d0
        sub.l   16(%sp),%d0
        move.l  4(%sp),%d1
        sub.l   20(%sp),%d1
        muls.w  %d1,%d0
        move.l  48(%sp),%d1
        sub.l   20(%sp),%d1
        move.l  0(%sp),%d2
        sub.l   16(%sp),%d2
        muls.w  %d2,%d1
        sub.l   %d1,%d0
        move.l  %d0,%d1

        move.l  60(%sp),%d7
        beq     L_r_init_done
        neg.l   %d3
        neg.l   %d1
L_r_init_done:
        move.l  %d3,80(%sp)
        move.l  %d1,84(%sp)

        move.l  8(%sp),%d0
        sub.l   16(%sp),%d0
        move.l  16(%sp),%d1
        sub.l   0(%sp),%d1
        move.l  60(%sp),%d7
        beq     L_r_dyd_done
        neg.l   %d0
        neg.l   %d1
L_r_dyd_done:
        move.l  %d0,88(%sp)
        move.l  %d1,92(%sp)

        move.l  44(%sp),%d0
        sub.l   40(%sp),%d0
        move.l  %d0,120(%sp)

L_r_yloop:
        move.l  80(%sp),%d0
        move.l  %d0,108(%sp)
        move.l  84(%sp),%d0
        move.l  %d0,112(%sp)
        move.l  56(%sp),%d2
        sub.l   %d0,%d2
        sub.l   108(%sp),%d2
        move.l  %d2,116(%sp)

        clr.l   100(%sp)
        move.l  120(%sp),%d0
        move.l  %d0,104(%sp)
        clr.l   124(%sp)

        move.l  108(%sp),%d0
        move.l  28(%sp),%d1
        bsr     L_r_bounds_edge
        tst.l   124(%sp)
        bne     L_r_next_y

        move.l  112(%sp),%d0
        move.l  32(%sp),%d1
        bsr     L_r_bounds_edge
        tst.l   124(%sp)
        bne     L_r_next_y

        move.l  116(%sp),%d0
        move.l  36(%sp),%d1
        bsr     L_r_bounds_edge
        tst.l   124(%sp)
        bne     L_r_next_y

        move.l  100(%sp),%d0
        cmp.l   104(%sp),%d0
        bgt     L_r_next_y

        move.l  %d0,%d1
        add.l   40(%sp),%d1
        move.l  %d1,72(%sp)

        move.l  104(%sp),%d1
        add.l   40(%sp),%d1
        move.l  %d1,76(%sp)

        bra     L_r_fill

L_r_fill:
        move.l  96(%sp),%d5
        move.l  72(%sp),%d4
        move.l  76(%sp),%d3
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
        move.l  %d4,%d1
        lsr.l   #3,%d1
        move.l  %d1,%d2
        lsl.l   #5,%d2
        adda.l  %d2,%a0
        move.l  %d3,%d2
        lsr.l   #3,%d2
        cmp.l   %d2,%d1
        bne     L_r_multi

        move.l  %d4,%d0
        andi.l  #7,%d0
        lsl.l   #3,%d0
        move.l  %d3,%d7
        andi.l  #7,%d7
        add.l   %d7,%d0
        bsr     L_r_apply
        bra     L_r_next_y

L_r_multi:
        move.l  %d4,%d0
        andi.l  #7,%d0
        lsl.l   #3,%d0
        addq.l  #7,%d0
        bsr     L_r_apply
        lea     32(%a0),%a0
        move.l  %d2,%d7
        sub.l   %d1,%d7
        subq.l  #1,%d7
        ble     L_r_last
L_r_mid:
        move.l  %d5,(%a0)
        lea     32(%a0),%a0
        subq.l  #1,%d7
        bne     L_r_mid
L_r_last:
        move.l  %d3,%d0
        andi.l  #7,%d0
        bsr     L_r_apply
        bra     L_r_next_y

L_r_apply:
        move.l  %d0,%d7
        lsl.l   #2,%d7
        movea.l %a3,%a1
        adda.l  %d7,%a1
        move.l  (%a1),%d7
        move.l  %d7,%d0
        not.l   %d0
        and.l   (%a0),%d0
        and.l   %d5,%d7
        or.l    %d7,%d0
        move.l  %d0,(%a0)
        rts

L_r_next_y:
        move.l  80(%sp),%d0
        add.l   88(%sp),%d0
        move.l  %d0,80(%sp)
        move.l  84(%sp),%d0
        add.l   92(%sp),%d0
        move.l  %d0,84(%sp)
        move.l  64(%sp),%d0
        addq.l  #1,%d0
        move.l  %d0,64(%sp)
        cmp.l   52(%sp),%d0
        ble     L_r_yloop

L_r_done:
        adda.l  #128,%sp
        movem.l (%sp)+,%d2-%d7/%a2-%a6
        rts

L_r_bounds_edge:
        tst.l   %d1
        beq     L_r_be_szero
        bmi     L_r_be_sneg

        tst.l   %d0
        bge     L_r_be_done
        move.l  %d0,%d2
        neg.l   %d2
        move.l  %d2,%d3
        move.w  %d1,%d4
        divs.w  %d4,%d3
        bvs     L_r_be_empty
        move.w  %d3,%d5
        swap    %d3
        tst.w   %d3
        beq     L_r_be_ceil_done
        addq.w  #1,%d5
L_r_be_ceil_done:
        ext.l   %d5
        cmp.l   100(%a4),%d5
        ble     L_r_be_done
        move.l  %d5,100(%a4)
        bra     L_r_be_done

L_r_be_sneg:
        tst.l   %d0
        blt     L_r_be_empty
        move.w  %d1,%d4
        neg.w   %d4
        move.l  %d0,%d3
        divs.w  %d4,%d3
        bvs     L_r_be_done
        move.w  %d3,%d5
        ext.l   %d5
        cmp.l   104(%a4),%d5
        bge     L_r_be_done
        move.l  %d5,104(%a4)
        bra     L_r_be_done

L_r_be_szero:
        tst.l   %d0
        blt     L_r_be_empty

L_r_be_done:
        rts

L_r_be_empty:
        move.l  #1,124(%a4)
        rts

        .balign 4
L_mask_table:
        .dc.l   0xF0000000, 0xFF000000, 0xFFF00000, 0xFFFF0000, 0xFFFFF000, 0xFFFFFF00, 0xFFFFFFF0, 0xFFFFFFFF
        .dc.l   0x00000000, 0x0F000000, 0x0FF00000, 0x0FFF0000, 0x0FFFF000, 0x0FFFFF00, 0x0FFFFFF0, 0x0FFFFFFF
        .dc.l   0x00000000, 0x00000000, 0x00F00000, 0x00FF0000, 0x00FFF000, 0x00FFFF00, 0x00FFFFF0, 0x00FFFFFF
        .dc.l   0x00000000, 0x00000000, 0x00000000, 0x000F0000, 0x000FF000, 0x000FFF00, 0x000FFFF0, 0x000FFFFF
        .dc.l   0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000F000, 0x0000FF00, 0x0000FFF0, 0x0000FFFF
        .dc.l   0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000F00, 0x00000FF0, 0x00000FFF
        .dc.l   0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x000000F0, 0x000000FF
        .dc.l   0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x0000000F

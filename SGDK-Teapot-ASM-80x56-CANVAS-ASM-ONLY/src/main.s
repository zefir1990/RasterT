        .text
        .globl  main

        .equ    NVERT,129
        .equ    NTRI,240
        .equ    NTILES,1120
        .equ    TILE_BASE,16
        .equ    FOCAL,7680
        .equ    CAMDIST,384
        .equ    CX0,160
        .equ    CY0,112
        .equ    ANGLE_INC,64
        .equ    ANGLE_MAX,23040
        .equ    DBUCKETS,32

main:
        movem.l %d2-%d7/%a2-%a6,-(%sp)
        bsr     vdp_init
        clr.w   angleVar
        clr.w   hasPrev
mloop:
        bsr     compute_trig
        bsr     transform_all

        move.w  curMinX,%d0
        subq.w  #2,%d0
        bge     1f
        clr.w   %d0
1:      move.w  %d0,curMinX
        move.w  curMinY,%d0
        subq.w  #2,%d0
        bge     2f
        clr.w   %d0
2:      move.w  %d0,curMinY
        move.w  curMaxX,%d0
        addq.w  #2,%d0
        cmpi.w  #319,%d0
        ble     3f
        move.w  #319,%d0
3:      move.w  %d0,curMaxX
        move.w  curMaxY,%d0
        addq.w  #2,%d0
        cmpi.w  #223,%d0
        ble     4f
        move.w  #223,%d0
4:      move.w  %d0,curMaxY

        bsr     clear_regions
        bsr     compute_buckets
        bsr     draw_all
        bsr     upload_dirty

        move.w  curMinX,previousMinX
        move.w  curMinY,previousMinY
        move.w  curMaxX,previousMaxX
        move.w  curMaxY,previousMaxY
        move.w  #1,hasPrev

        move.w  angleVar,%d0
        addi.w  #ANGLE_INC,%d0
        cmpi.w  #ANGLE_MAX,%d0
        blt     5f
        subi.w  #ANGLE_MAX,%d0
5:      move.w  %d0,angleVar

        jsr     SYS_doVBlankProcess
        bra     mloop

fmul:
        muls.w  %d1,%d0
        asr.l   #6,%d0
        rts

fdiv:
        ext.l   %d0
        lsl.l   #6,%d0
        divs.w  %d1,%d0
        rts

getsin:
        move.w  %d0,%d1
        lsr.w   #4,%d1
        lsl.w   #1,%d1
        lea     sin_table,%a0
        move.w  (%a0,%d1.w),%d0
        rts

getcos:
        move.w  %d0,%d1
        lsr.w   #4,%d1
        addi.w  #360,%d1
        cmpi.w  #1440,%d1
        blt     6f
        subi.w  #1440,%d1
6:      lsl.w   #1,%d1
        lea     sin_table,%a0
        move.w  (%a0,%d1.w),%d0
        rts

compute_trig:
        move.w  angleVar,%d0
        bsr     getcos
        move.w  %d0,trigCx
        move.w  angleVar,%d0
        bsr     getsin
        move.w  %d0,trigSx

        move.w  angleVar,%d0
        ext.l   %d0
        lsl.l   #2,%d0
        move.w  #5,%d1
        divs.w  %d1,%d0
        move.w  %d0,%d6

        move.w  %d6,%d0
        bsr     getcos
        move.w  %d0,trigCy
        move.w  %d6,%d0
        bsr     getsin
        move.w  %d0,trigSy

        move.w  angleVar,%d0
        ext.l   %d0
        move.l  %d0,%d1
        lsl.l   #1,%d0
        add.l   %d1,%d0
        move.w  #5,%d1
        divs.w  %d1,%d0
        move.w  %d0,%d6

        move.w  %d6,%d0
        bsr     getcos
        move.w  %d0,trigCz
        move.w  %d6,%d0
        bsr     getsin
        move.w  %d0,trigSz
        rts

transform_all:
        lea     teapot_vertices,%a3
        lea     rotated,%a4
        lea     projected,%a5
        move.w  #NVERT-1,%d7
        move.w  #319,curMinX
        move.w  #223,curMinY
        move.w  #0,curMaxX
        move.w  #0,curMaxY
tv_loop:
        move.w  (%a3)+,%d2
        move.w  (%a3)+,%d3
        move.w  (%a3)+,%d4

        move.w  %d3,%d0
        move.w  trigCx,%d1
        bsr     fmul
        move.w  %d0,%d5
        move.w  %d4,%d0
        move.w  trigSx,%d1
        bsr     fmul
        sub.w   %d0,%d5

        move.w  %d3,%d0
        move.w  trigSx,%d1
        bsr     fmul
        move.w  %d0,%d6
        move.w  %d4,%d0
        move.w  trigCx,%d1
        bsr     fmul
        add.w   %d0,%d6
        move.w  %d5,%d3
        move.w  %d6,%d4

        move.w  %d2,%d0
        move.w  trigCy,%d1
        bsr     fmul
        move.w  %d0,%d5
        move.w  %d4,%d0
        move.w  trigSy,%d1
        bsr     fmul
        add.w   %d0,%d5

        move.w  %d2,%d0
        move.w  trigSy,%d1
        bsr     fmul
        move.w  %d0,%d6
        neg.w   %d6
        move.w  %d4,%d0
        move.w  trigCy,%d1
        bsr     fmul
        add.w   %d0,%d6
        move.w  %d5,%d2
        move.w  %d6,%d4

        move.w  %d2,%d0
        move.w  trigCz,%d1
        bsr     fmul
        move.w  %d0,%d5
        move.w  %d3,%d0
        move.w  trigSz,%d1
        bsr     fmul
        sub.w   %d0,%d5

        move.w  %d2,%d0
        move.w  trigSz,%d1
        bsr     fmul
        move.w  %d0,%d6
        move.w  %d3,%d0
        move.w  trigCz,%d1
        bsr     fmul
        add.w   %d0,%d6
        move.w  %d5,%d2
        move.w  %d6,%d3

        move.w  %d2,(%a4)+
        move.w  %d3,(%a4)+
        move.w  %d4,(%a4)+

        move.w  %d4,%d5
        addi.w  #CAMDIST,%d5

        move.w  %d2,%d0
        move.w  #FOCAL,%d1
        bsr     fmul
        move.w  %d5,%d1
        bsr     fdiv
        asr.w   #6,%d0
        addi.w  #CX0,%d0
        move.w  %d0,(%a5)+
        cmp.w   curMinX,%d0
        bge     7f
        move.w  %d0,curMinX
7:      cmp.w   curMaxX,%d0
        ble     8f
        move.w  %d0,curMaxX
8:
        move.w  %d3,%d0
        move.w  #FOCAL,%d1
        bsr     fmul
        move.w  %d5,%d1
        bsr     fdiv
        asr.w   #6,%d0
        move.w  #CY0,%d1
        sub.w   %d0,%d1
        move.w  %d1,(%a5)+
        cmp.w   curMinY,%d1
        bge     9f
        move.w  %d1,curMinY
9:      cmp.w   curMaxY,%d1
        ble     10f
        move.w  %d1,curMaxY
10:     dbra    %d7,tv_loop
        rts

clear_regions:
        tst.w   hasPrev
        beq     11f
        move.w  previousMinX,%d0
        move.w  previousMinY,%d1
        move.w  previousMaxX,%d2
        move.w  previousMaxY,%d3
        bsr     clear_rect
11:     move.w  curMinX,%d0
        move.w  curMinY,%d1
        move.w  curMaxX,%d2
        move.w  curMaxY,%d3
        bsr     clear_rect
        rts

clear_rect:
        tst.w   %d0
        bge     12f
        clr.w   %d0
12:     tst.w   %d1
        bge     13f
        clr.w   %d1
13:     cmpi.w  #320,%d2
        blt     14f
        move.w  #319,%d2
14:     cmpi.w  #224,%d3
        blt     15f
        move.w  #223,%d3
15:     cmp.w   %d2,%d0
        bgt     cret
        cmp.w   %d3,%d1
        bgt     cret
        lsr.w   #3,%d0
        lsr.w   #3,%d1
        lsr.w   #3,%d2
        lsr.w   #3,%d3
        move.w  %d1,%d4
ty_loop:
        move.w  %d4,%d6
        ext.l   %d6
        mulu.w  #1280,%d6
        lea     tileData,%a0
        adda.l  %d6,%a0
        move.w  %d0,%d5
tx_loop:
        move.w  %d5,%d6
        ext.l   %d6
        lsl.l   #5,%d6
        movea.l %a0,%a1
        adda.l  %d6,%a1
        moveq   #7,%d6
zloop:
        clr.l   (%a1)+
        dbra    %d6,zloop
        move.w  %d4,%d6
        ext.l   %d6
        mulu.w  #40,%d6
        add.w   %d5,%d6
        lea     dirty,%a1
        adda.w  %d6,%a1
        move.b  #1,(%a1)
        addq.w  #1,%d5
        cmp.w   %d2,%d5
        ble     tx_loop
        addq.w  #1,%d4
        cmp.w   %d3,%d4
        ble     ty_loop
cret:
        rts

compute_buckets:
        lea     teapot_triangles,%a3
        lea     rotated,%a4
        lea     triBucket,%a5
        lea     triShade,%a6
        move.w  #NTRI-1,%d7
cb_loop:
        lea     tv,%a0
        clr.w   %d3
        moveq   #2,%d6
cb_loadv:
        move.w  (%a3)+,%d0
        ext.l   %d0
        move.l  %d0,%d1
        mulu.w  #6,%d1
        add.w   4(%a4,%d1.w),%d3
        move.w  (%a4,%d1.w),%d2
        asr.w   #3,%d2
        move.w  %d2,(%a0)+
        move.w  2(%a4,%d1.w),%d2
        asr.w   #3,%d2
        move.w  %d2,(%a0)+
        move.w  4(%a4,%d1.w),%d2
        asr.w   #3,%d2
        move.w  %d2,(%a0)+
        dbra    %d6,cb_loadv
        move.w  %d3,%d0
        ext.l   %d0
        move.w  #3,%d1
        divs.w  %d1,%d0
        ext.l   %d0
        addi.l  #128,%d0
        asr.l   #3,%d0
        tst.l   %d0
        bge     30f
        moveq   #0,%d0
30:     cmpi.l  #DBUCKETS,%d0
        blt     31f
        move.l  #DBUCKETS-1,%d0
31:     move.b  %d0,(%a5)+
        lea     tv,%a0
        move.w  8(%a0),%d0
        sub.w   2(%a0),%d0
        move.w  16(%a0),%d1
        sub.w   4(%a0),%d1
        muls.w  %d1,%d0
        move.w  10(%a0),%d2
        sub.w   4(%a0),%d2
        move.w  14(%a0),%d3
        sub.w   2(%a0),%d3
        muls.w  %d3,%d2
        sub.l   %d2,%d0
        move.w  %d0,nX
        move.w  10(%a0),%d0
        sub.w   4(%a0),%d0
        move.w  12(%a0),%d1
        sub.w   (%a0),%d1
        muls.w  %d1,%d0
        move.w  6(%a0),%d2
        sub.w   (%a0),%d2
        move.w  16(%a0),%d3
        sub.w   4(%a0),%d3
        muls.w  %d3,%d2
        sub.l   %d2,%d0
        move.w  %d0,nY
        move.w  6(%a0),%d0
        sub.w   (%a0),%d0
        move.w  14(%a0),%d1
        sub.w   2(%a0),%d1
        muls.w  %d1,%d0
        move.w  8(%a0),%d2
        sub.w   2(%a0),%d2
        move.w  12(%a0),%d3
        sub.w   (%a0),%d3
        muls.w  %d3,%d2
        sub.l   %d2,%d0
        move.w  %d0,nZ
        move.w  nX,%d0
        add.w   %d0,%d0
        add.w   nX,%d0
        move.w  nY,%d6
        lsl.w   #2,%d6
        sub.w   %d0,%d6
        move.w  nZ,%d1
        lsl.w   #2,%d1
        add.w   nZ,%d1
        sub.w   %d1,%d6
        tst.w   %d6
        bpl     32f
        neg.w   %d6
32:     move.w  nX,%d0
        tst.w   %d0
        bpl     33f
        neg.w   %d0
33:     move.w  nY,%d1
        tst.w   %d1
        bpl     34f
        neg.w   %d1
34:     add.w   %d1,%d0
        move.w  nZ,%d1
        tst.w   %d1
        bpl     35f
        neg.w   %d1
35:     add.w   %d1,%d0
        cmpi.w  #3456,%d0
        ble     36f
        move.w  #3456,%d0
36:     lsl.w   #1,%d0
        lea     recip_table,%a0
        move.w  (%a0,%d0.w),%d1
        muls.w  %d1,%d6
        move.l  %d6,%d0
        lsl.l   #3,%d6
        lsl.l   #2,%d0
        add.l   %d0,%d6
        asr.l   #8,%d6
        asr.l   #4,%d6
        addq.w  #3,%d6
        cmpi.w  #2,%d6
        bge     37f
        moveq   #2,%d6
37:     cmpi.w  #15,%d6
        ble     38f
        move.w  #15,%d6
38:     move.b  %d6,(%a6)+
        dbra    %d7,cb_loop
        rts

draw_all:
        move.w  #DBUCKETS-1,curBucket
db_bucket:
        clr.w   curTri
db_tri:
        lea     triBucket,%a0
        move.w  curTri,%d0
        move.b  (%a0,%d0.w),%d1
        andi.w  #0x00FF,%d1
        move.w  curBucket,%d0
        cmp.w   %d0,%d1
        bne     db_next
        bsr     draw_triangle
db_next:
        addq.w  #1,curTri
        cmpi.w  #NTRI,curTri
        blt     db_tri
        move.w  curBucket,%d0
        subq.w  #1,%d0
        move.w  %d0,curBucket
        tst.w   %d0
        bge     db_bucket
        rts

draw_triangle:
        move.w  curTri,%d0
        ext.l   %d0
        mulu.w  #6,%d0
        lea     teapot_triangles,%a0
        adda.l  %d0,%a0
        lea     projected,%a1
        lea     ptX,%a2
        lea     ptY,%a3
        moveq   #2,%d7
dt_load:
        move.w  (%a0)+,%d0
        ext.l   %d0
        lsl.l   #2,%d0
        move.w  (%a1,%d0.w),%d1
        move.w  2(%a1,%d0.w),%d2
        move.w  %d1,(%a2)+
        move.w  %d2,(%a3)+
        dbra    %d7,dt_load

        lea     ptX,%a2
        move.w  (%a2),%d0
        add.w   2(%a2),%d0
        add.w   4(%a2),%d0
        ext.l   %d0
        move.w  #3,%d1
        divs.w  %d1,%d0
        move.w  %d0,gx
        lea     ptY,%a3
        move.w  (%a3),%d0
        add.w   2(%a3),%d0
        add.w   4(%a3),%d0
        ext.l   %d0
        move.w  #3,%d1
        divs.w  %d1,%d0
        move.w  %d0,gy

        lea     ptX,%a2
        lea     ptY,%a3
        lea     rasterParams,%a4
        moveq   #2,%d7
dt_emit:
        move.w  (%a2)+,%d0
        move.w  gx,%d1
        cmp.w   %d1,%d0
        ble     20f
        addq.w  #1,%d0
        bra     21f
20:     bge     21f
        subq.w  #1,%d0
21:     ext.l   %d0
        move.l  %d0,(%a4)+
        move.w  (%a3)+,%d0
        move.w  gy,%d1
        cmp.w   %d1,%d0
        ble     22f
        addq.w  #1,%d0
        bra     23f
22:     bge     23f
        subq.w  #1,%d0
23:     ext.l   %d0
        move.l  %d0,(%a4)+
        dbra    %d7,dt_emit

        lea     triShade,%a0
        move.w  curTri,%d0
        move.b  (%a0,%d0.w),%d1
        andi.l  #0x000000FF,%d1
        move.l  %d1,(%a4)+
        lea     tileData,%a0
        move.l  %a0,(%a4)+

        lea     rasterParams,%a0
        move.l  %a0,-(%sp)
        jsr     asm_rasterize
        adda.l  #4,%sp
        rts

upload_dirty:
        clr.w   %d7
ud_scan:
        cmpi.w  #NTILES,%d7
        bge     ud_done
        lea     dirty,%a0
        move.b  (%a0,%d7.w),%d0
        tst.b   %d0
        bne     ud_run
        addq.w  #1,%d7
        bra     ud_scan
ud_run:
        move.w  %d7,%d6
ud_extend:
        addq.w  #1,%d7
        cmpi.w  #NTILES,%d7
        bge     ud_emit
        move.b  (%a0,%d7.w),%d0
        tst.b   %d0
        bne     ud_extend
ud_emit:
        move.w  %d7,%d0
        sub.w   %d6,%d0
        move.w  %d6,%d1
        ext.l   %d1
        lsl.l   #5,%d1
        lea     tileData,%a1
        adda.l  %d1,%a1
        move.w  %d6,%d2
        addi.w  #TILE_BASE,%d2
        move.w  %d6,%d5
ud_clear:
        cmp.w   %d7,%d5
        bge     ud_cleared
        move.b  #0,(%a0,%d5.w)
        addq.w  #1,%d5
        bra     ud_clear
ud_cleared:
        ext.l   %d0
        ext.l   %d2
        move.l  #2,-(%sp)
        move.l  %d0,-(%sp)
        move.l  %d2,-(%sp)
        move.l  %a1,-(%sp)
        jsr     VDP_loadTileData
        adda.l  #16,%sp
        bra     ud_scan
ud_done:
        rts

vdp_init:
        clr.l   -(%sp)
        jsr     VDP_setEnable
        adda.l  #4,%sp
        jsr     VDP_setScreenWidth320
        move.l  #1,-(%sp)
        move.l  #32,-(%sp)
        move.l  #64,-(%sp)
        jsr     VDP_setPlaneSize
        adda.l  #12,%sp
        move.l  #1,-(%sp)
        lea     palette_data,%a0
        move.l  %a0,-(%sp)
        clr.l   -(%sp)
        jsr     PAL_setPalette
        adda.l  #12,%sp
        move.l  #1,-(%sp)
        move.l  #NTILES,-(%sp)
        move.l  #TILE_BASE,-(%sp)
        clr.l   -(%sp)
        jsr     VDP_fillTileData
        adda.l  #16,%sp
        move.l  #1,-(%sp)
        move.l  #40,-(%sp)
        move.l  #28,-(%sp)
        move.l  #40,-(%sp)
        clr.l   -(%sp)
        clr.l   -(%sp)
        lea     tilemap_data,%a0
        move.l  %a0,-(%sp)
        clr.l   -(%sp)
        jsr     VDP_setTileMapDataRect
        adda.l  #32,%sp
        move.l  #1,-(%sp)
        jsr     VDP_setEnable
        adda.l  #4,%sp
        rts

        .bss
        .balign 4
tileData:       .space 35840
dirty:          .space 1120
rasterParams:   .space 32
rotated:        .space 774
projected:      .space 516
triBucket:      .space 240
triShade:       .space 240
ptX:            .space 6
ptY:            .space 6
curMinX:        .space 2
curMinY:        .space 2
curMaxX:        .space 2
curMaxY:        .space 2
previousMinX:   .space 2
previousMinY:   .space 2
previousMaxX:   .space 2
previousMaxY:   .space 2
hasPrev:        .space 2
angleVar:       .space 2
trigCx:         .space 2
trigSx:         .space 2
trigCy:         .space 2
trigSy:         .space 2
trigCz:         .space 2
trigSz:         .space 2
curBucket:      .space 2
curTri:         .space 2
gx:             .space 2
gy:             .space 2
tv:             .space 18
nX:             .space 2
nY:             .space 2
nZ:             .space 2

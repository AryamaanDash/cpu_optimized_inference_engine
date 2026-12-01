	.build_version macos, 26, 4	sdk_version 26, 4
	.section	__TEXT,__text,regular,pure_instructions
	.globl	__ZN9inference6detail21matmul_ikj_contiguousERKNS_6MatrixES3_ ; -- Begin function _ZN9inference6detail21matmul_ikj_contiguousERKNS_6MatrixES3_
	.p2align	2
__ZN9inference6detail21matmul_ikj_contiguousERKNS_6MatrixES3_: ; @_ZN9inference6detail21matmul_ikj_contiguousERKNS_6MatrixES3_
Lfunc_begin0:
	.cfi_startproc
	.cfi_personality 155, ___gxx_personality_v0
	.cfi_lsda 16, Lexception0
; %bb.0:
	stp	x24, x23, [sp, #-64]!           ; 16-byte Folded Spill
	stp	x22, x21, [sp, #16]             ; 16-byte Folded Spill
	stp	x20, x19, [sp, #32]             ; 16-byte Folded Spill
	stp	x29, x30, [sp, #48]             ; 16-byte Folded Spill
	add	x29, sp, #48
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
	.cfi_offset w19, -24
	.cfi_offset w20, -32
	.cfi_offset w21, -40
	.cfi_offset w22, -48
	.cfi_offset w23, -56
	.cfi_offset w24, -64
	mov	x23, x1
	mov	x22, x0
	mov	x24, x8
	bl	__ZNK9inference6Matrix4colsEv
	mov	x19, x0
	mov	x0, x23
	bl	__ZNK9inference6Matrix4rowsEv
	cmp	x19, x0
	b.ne	LBB0_38
; %bb.1:
	mov	x0, x22
	bl	__ZNK9inference6Matrix4rowsEv
	mov	x19, x0
	mov	x0, x22
	bl	__ZNK9inference6Matrix4colsEv
	mov	x20, x0
	mov	x0, x23
	bl	__ZNK9inference6Matrix4colsEv
	mov	x21, x0
	mov	x0, x24
	mov	x1, x19
	mov	x2, x21
	bl	__ZN9inference6MatrixC1Emm
	cbz	x19, LBB0_37
; %bb.2:
	cbz	x21, LBB0_37
; %bb.3:
	cbz	x20, LBB0_37
; %bb.4:
	mov	x0, x22
	bl	__ZNK9inference6Matrix4dataEv
	mov	x22, x0
	mov	x0, x23
	bl	__ZNK9inference6Matrix4dataEv
	mov	x23, x0
	mov	x0, x24
	bl	__ZN9inference6Matrix4dataEv
	lsl	x8, x21, #2
	cmp	x21, #3
	b.hi	LBB0_12
; %bb.5:
	mov	x9, #0                          ; =0x0
	add	x10, x23, #8
	lsl	x11, x20, #2
	b	LBB0_7
LBB0_6:                                 ;   in Loop: Header=BB0_7 Depth=1
	add	x9, x9, #1
	add	x22, x22, x11
	cmp	x9, x19
	b.eq	LBB0_37
LBB0_7:                                 ; =>This Loop Header: Depth=1
                                        ;     Child Loop BB0_9 Depth 2
	mul	x12, x9, x21
	add	x12, x0, x12, lsl #2
	ldr	s0, [x12]
	mov	x13, x22
	mov	x14, x10
	mov	x15, x20
	b	LBB0_9
LBB0_8:                                 ;   in Loop: Header=BB0_9 Depth=2
	add	x14, x14, x8
	subs	x15, x15, #1
	b.eq	LBB0_6
LBB0_9:                                 ;   Parent Loop BB0_7 Depth=1
                                        ; =>  This Inner Loop Header: Depth=2
	ldr	s1, [x13], #4
	ldur	s2, [x14, #-8]
	fmadd	s0, s1, s2, s0
	str	s0, [x12]
	cmp	x21, #1
	b.eq	LBB0_8
; %bb.10:                               ;   in Loop: Header=BB0_9 Depth=2
	ldur	s2, [x14, #-4]
	ldr	s3, [x12, #4]
	fmadd	s2, s1, s2, s3
	str	s2, [x12, #4]
	cmp	x21, #2
	b.eq	LBB0_8
; %bb.11:                               ;   in Loop: Header=BB0_9 Depth=2
	ldr	s2, [x14]
	ldr	s3, [x12, #8]
	fmadd	s1, s1, s2, s3
	str	s1, [x12, #8]
	b	LBB0_8
LBB0_12:
	mov	x9, #0                          ; =0x0
	tbnz	x8, #63, LBB0_32
; %bb.13:
	mul	x10, x21, x20
	add	x10, x23, x10, lsl #2
	add	x11, x0, x8
	and	x12, x21, #0xfffffffffffffff0
	and	x13, x21, #0xc
	and	x14, x21, #0xfffffffffffffffc
	add	x15, x23, #32
	add	x16, x0, #32
	and	x17, x21, #0xfffffffffffffffc
	neg	x17, x17
	mov	x1, x0
	b	LBB0_15
LBB0_14:                                ;   in Loop: Header=BB0_15 Depth=1
	add	x9, x9, #1
	add	x16, x16, x8
	add	x1, x1, x8
	cmp	x9, x19
	b.eq	LBB0_37
LBB0_15:                                ; =>This Loop Header: Depth=1
                                        ;     Child Loop BB0_29 Depth 2
                                        ;       Child Loop BB0_30 Depth 3
                                        ;     Child Loop BB0_18 Depth 2
                                        ;       Child Loop BB0_21 Depth 3
                                        ;       Child Loop BB0_25 Depth 3
                                        ;       Child Loop BB0_27 Depth 3
	mul	x3, x8, x9
	add	x4, x11, x3
	mul	x2, x9, x20
	add	x2, x22, x2, lsl #2
	add	x3, x0, x3
	cmp	x3, x10
	mov	x3, #0                          ; =0x0
	ccmp	x23, x4, #2, lo
	b.lo	LBB0_28
; %bb.16:                               ;   in Loop: Header=BB0_15 Depth=1
	mov	x4, x23
	mov	x5, x15
	b	LBB0_18
LBB0_17:                                ;   in Loop: Header=BB0_18 Depth=2
	add	x3, x3, #1
	add	x5, x5, x8
	add	x4, x4, x8
	cmp	x3, x20
	b.eq	LBB0_14
LBB0_18:                                ;   Parent Loop BB0_15 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB0_21 Depth 3
                                        ;       Child Loop BB0_25 Depth 3
                                        ;       Child Loop BB0_27 Depth 3
	ldr	s0, [x2, x3, lsl #2]
	cmp	x21, #16
	b.hs	LBB0_20
; %bb.19:                               ;   in Loop: Header=BB0_18 Depth=2
	mov	x7, #0                          ; =0x0
	b	LBB0_24
LBB0_20:                                ;   in Loop: Header=BB0_18 Depth=2
	mov	x6, x16
	mov	x7, x5
	mov	x24, x12
LBB0_21:                                ;   Parent Loop BB0_15 Depth=1
                                        ;     Parent Loop BB0_18 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldp	q1, q2, [x7, #-32]
	ldp	q3, q4, [x7], #64
	ldp	q5, q6, [x6, #-32]
	ldp	q7, q16, [x6]
	fmla.4s	v5, v1, v0[0]
	fmla.4s	v6, v2, v0[0]
	fmla.4s	v7, v3, v0[0]
	fmla.4s	v16, v4, v0[0]
	stp	q5, q6, [x6, #-32]
	stp	q7, q16, [x6], #64
	subs	x24, x24, #16
	b.ne	LBB0_21
; %bb.22:                               ;   in Loop: Header=BB0_18 Depth=2
	cmp	x21, x12
	b.eq	LBB0_17
; %bb.23:                               ;   in Loop: Header=BB0_18 Depth=2
	mov	x7, x12
	mov	x6, x12
	cbz	x13, LBB0_27
LBB0_24:                                ;   in Loop: Header=BB0_18 Depth=2
	add	x6, x17, x7
	lsl	x24, x7, #2
	add	x7, x1, x24
	add	x24, x4, x24
LBB0_25:                                ;   Parent Loop BB0_15 Depth=1
                                        ;     Parent Loop BB0_18 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	q1, [x24], #16
	ldr	q2, [x7]
	fmla.4s	v2, v1, v0[0]
	str	q2, [x7], #16
	adds	x6, x6, #4
	b.ne	LBB0_25
; %bb.26:                               ;   in Loop: Header=BB0_18 Depth=2
	mov	x6, x14
	cmp	x21, x14
	b.eq	LBB0_17
LBB0_27:                                ;   Parent Loop BB0_15 Depth=1
                                        ;     Parent Loop BB0_18 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x4, x6, lsl #2]
	ldr	s2, [x1, x6, lsl #2]
	fmadd	s1, s0, s1, s2
	str	s1, [x1, x6, lsl #2]
	add	x6, x6, #1
	cmp	x21, x6
	b.ne	LBB0_27
	b	LBB0_17
LBB0_28:                                ;   in Loop: Header=BB0_15 Depth=1
	mov	x4, x23
LBB0_29:                                ;   Parent Loop BB0_15 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB0_30 Depth 3
	mov	x5, #0                          ; =0x0
	ldr	s0, [x2, x3, lsl #2]
LBB0_30:                                ;   Parent Loop BB0_15 Depth=1
                                        ;     Parent Loop BB0_29 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x4, x5, lsl #2]
	ldr	s2, [x1, x5, lsl #2]
	fmadd	s1, s0, s1, s2
	str	s1, [x1, x5, lsl #2]
	add	x5, x5, #1
	cmp	x21, x5
	b.ne	LBB0_30
; %bb.31:                               ;   in Loop: Header=BB0_29 Depth=2
	add	x3, x3, #1
	add	x4, x4, x8
	cmp	x3, x20
	b.ne	LBB0_29
	b	LBB0_14
LBB0_32:                                ; =>This Loop Header: Depth=1
                                        ;     Child Loop BB0_33 Depth 2
                                        ;       Child Loop BB0_34 Depth 3
	mov	x10, #0                         ; =0x0
	mul	x11, x9, x20
	add	x11, x22, x11, lsl #2
	mov	x12, x23
LBB0_33:                                ;   Parent Loop BB0_32 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB0_34 Depth 3
	ldr	s0, [x11, x10, lsl #2]
	mov	x13, x12
	mov	x14, x0
	mov	x15, x21
LBB0_34:                                ;   Parent Loop BB0_32 Depth=1
                                        ;     Parent Loop BB0_33 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x13], #4
	ldr	s2, [x14]
	fmadd	s1, s0, s1, s2
	str	s1, [x14], #4
	subs	x15, x15, #1
	b.ne	LBB0_34
; %bb.35:                               ;   in Loop: Header=BB0_33 Depth=2
	add	x10, x10, #1
	add	x12, x12, x8
	cmp	x10, x20
	b.ne	LBB0_33
; %bb.36:                               ;   in Loop: Header=BB0_32 Depth=1
	add	x9, x9, #1
	add	x0, x0, x8
	cmp	x9, x19
	b.ne	LBB0_32
LBB0_37:
	ldp	x29, x30, [sp, #48]             ; 16-byte Folded Reload
	ldp	x20, x19, [sp, #32]             ; 16-byte Folded Reload
	ldp	x22, x21, [sp, #16]             ; 16-byte Folded Reload
	ldp	x24, x23, [sp], #64             ; 16-byte Folded Reload
	ret
LBB0_38:
	mov	w0, #16                         ; =0x10
	bl	___cxa_allocate_exception
	mov	x19, x0
Ltmp0:
Lloh0:
	adrp	x1, l_.str@PAGE
Lloh1:
	add	x1, x1, l_.str@PAGEOFF
	bl	__ZNSt16invalid_argumentC1B9nqe210106EPKc
Ltmp1:
; %bb.39:
	mov	x0, x19
	bl	__ZN9inference6detail21matmul_ikj_contiguousERKNS_6MatrixES3_.cold.1
LBB0_40:
Ltmp2:
	mov	x20, x0
	mov	x0, x19
	bl	___cxa_free_exception
	mov	x0, x20
	bl	__Unwind_Resume
	.loh AdrpAdd	Lloh0, Lloh1
Lfunc_end0:
	.cfi_endproc
	.section	__TEXT,__gcc_except_tab
	.p2align	2, 0x0
GCC_except_table0:
Lexception0:
	.byte	255                             ; @LPStart Encoding = omit
	.byte	255                             ; @TType Encoding = omit
	.byte	1                               ; Call site Encoding = uleb128
	.uleb128 Lcst_end0-Lcst_begin0
Lcst_begin0:
	.uleb128 Lfunc_begin0-Lfunc_begin0      ; >> Call Site 1 <<
	.uleb128 Ltmp0-Lfunc_begin0             ;   Call between Lfunc_begin0 and Ltmp0
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp0-Lfunc_begin0             ; >> Call Site 2 <<
	.uleb128 Ltmp1-Ltmp0                    ;   Call between Ltmp0 and Ltmp1
	.uleb128 Ltmp2-Lfunc_begin0             ;     jumps to Ltmp2
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp1-Lfunc_begin0             ; >> Call Site 3 <<
	.uleb128 Lfunc_end0-Ltmp1               ;   Call between Ltmp1 and Lfunc_end0
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
Lcst_end0:
	.p2align	2, 0x0
                                        ; -- End function
	.section	__TEXT,__text,regular,pure_instructions
	.globl	__ZN9inference11matmul_neonERKNS_6MatrixES2_ ; -- Begin function _ZN9inference11matmul_neonERKNS_6MatrixES2_
	.p2align	2
__ZN9inference11matmul_neonERKNS_6MatrixES2_: ; @_ZN9inference11matmul_neonERKNS_6MatrixES2_
Lfunc_begin1:
	.cfi_startproc
	.cfi_personality 155, ___gxx_personality_v0
	.cfi_lsda 16, Lexception1
; %bb.0:
	sub	sp, sp, #160
	stp	x28, x27, [sp, #64]             ; 16-byte Folded Spill
	stp	x26, x25, [sp, #80]             ; 16-byte Folded Spill
	stp	x24, x23, [sp, #96]             ; 16-byte Folded Spill
	stp	x22, x21, [sp, #112]            ; 16-byte Folded Spill
	stp	x20, x19, [sp, #128]            ; 16-byte Folded Spill
	stp	x29, x30, [sp, #144]            ; 16-byte Folded Spill
	add	x29, sp, #144
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
	.cfi_offset w19, -24
	.cfi_offset w20, -32
	.cfi_offset w21, -40
	.cfi_offset w22, -48
	.cfi_offset w23, -56
	.cfi_offset w24, -64
	.cfi_offset w25, -72
	.cfi_offset w26, -80
	.cfi_offset w27, -88
	.cfi_offset w28, -96
	mov	x23, x1
	mov	x22, x0
	mov	x24, x8
	bl	__ZNK9inference6Matrix4colsEv
	mov	x19, x0
	mov	x0, x23
	bl	__ZNK9inference6Matrix4rowsEv
	cmp	x19, x0
	b.ne	LBB1_83
; %bb.1:
	mov	x0, x22
	bl	__ZNK9inference6Matrix4rowsEv
	mov	x20, x0
	mov	x0, x22
	bl	__ZNK9inference6Matrix4colsEv
	mov	x19, x0
	mov	x0, x23
	bl	__ZNK9inference6Matrix4colsEv
	mov	x21, x0
	mov	x0, x24
	mov	x1, x20
	mov	x2, x21
	bl	__ZN9inference6MatrixC1Emm
	cbz	x20, LBB1_42
; %bb.2:
	cbz	x21, LBB1_42
; %bb.3:
	cbz	x19, LBB1_42
; %bb.4:
	mov	x0, x22
	bl	__ZNK9inference6Matrix4dataEv
	mov	x22, x0
	mov	x0, x23
	bl	__ZNK9inference6Matrix4dataEv
	mov	x23, x0
	mov	x0, x24
	bl	__ZN9inference6Matrix4dataEv
	lsl	x8, x21, #2
	cmp	x21, #3
	b.ls	LBB1_34
; %bb.5:
	stp	x23, x22, [sp, #16]             ; 16-byte Folded Spill
	str	x20, [sp]                       ; 8-byte Folded Spill
	ands	x9, x20, #0xfffffffffffffffc
	b.eq	LBB1_41
; %bb.6:
	mov	x10, #0                         ; =0x0
	add	x14, x19, x19, lsl #1
	add	x16, x21, x21, lsl #1
	and	x11, x21, #0xfffffffffffffff0
	and	x12, x21, #0xfffffffffffffffc
	lsl	x13, x19, #3
	lsl	x14, x14, #2
	lsl	x15, x21, #3
	lsl	x16, x16, #2
	ldp	x6, x3, [sp, #16]               ; 16-byte Folded Reload
	add	x17, x6, #32
	str	x17, [sp, #32]                  ; 8-byte Folded Spill
	add	x1, x3, x14
	add	x2, x3, x13
	and	x17, x8, #0xffffffffffffffc0
	add	x17, x6, x17
	stp	x17, x0, [sp, #48]              ; 16-byte Folded Spill
	lsl	x4, x19, #4
	add	x5, x0, x8
	lsl	x17, x21, #4
	str	x17, [sp, #40]                  ; 8-byte Folded Spill
	add	x7, x0, x15
	and	x24, x21, #0x3
	and	x17, x8, #0xfffffffffffffff0
	add	x25, x17, x16
	add	x17, x6, x17
	str	x17, [sp, #8]                   ; 8-byte Folded Spill
	mov	x27, x0
	mov	x22, x3
	add	x30, x3, x19, lsl #2
	b	LBB1_8
LBB1_7:                                 ;   in Loop: Header=BB1_8 Depth=1
	add	x10, x10, #4
	add	x22, x22, x4
	add	x1, x1, x4
	add	x2, x2, x4
	add	x30, x30, x4
	ldr	x17, [sp, #40]                  ; 8-byte Folded Reload
	add	x27, x27, x17
	add	x5, x5, x17
	add	x7, x7, x17
	cmp	x10, x9
	ldr	x0, [sp, #56]                   ; 8-byte Folded Reload
	b.hs	LBB1_41
LBB1_8:                                 ; =>This Loop Header: Depth=1
                                        ;     Child Loop BB1_10 Depth 2
                                        ;       Child Loop BB1_11 Depth 3
                                        ;     Child Loop BB1_14 Depth 2
                                        ;       Child Loop BB1_15 Depth 3
                                        ;     Child Loop BB1_19 Depth 2
                                        ;       Child Loop BB1_20 Depth 3
                                        ;     Child Loop BB1_23 Depth 2
                                        ;       Child Loop BB1_24 Depth 3
                                        ;     Child Loop BB1_27 Depth 2
                                        ;       Child Loop BB1_28 Depth 3
                                        ;     Child Loop BB1_31 Depth 2
                                        ;       Child Loop BB1_32 Depth 3
	mul	x17, x10, x21
	add	x26, x0, x17, lsl #2
	cbz	x11, LBB1_13
; %bb.9:                                ;   in Loop: Header=BB1_8 Depth=1
	mov	x17, #0                         ; =0x0
	ldr	x23, [sp, #32]                  ; 8-byte Folded Reload
LBB1_10:                                ;   Parent Loop BB1_8 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_11 Depth 3
	movi.2d	v0, #0000000000000000
	mov	x3, x23
	movi.2d	v1, #0000000000000000
	mov	x28, x22
	movi.2d	v2, #0000000000000000
	mov	x20, x19
	movi.2d	v4, #0000000000000000
	movi.2d	v6, #0000000000000000
	movi.2d	v17, #0000000000000000
	movi.2d	v18, #0000000000000000
	movi.2d	v19, #0000000000000000
	movi.2d	v20, #0000000000000000
	movi.2d	v21, #0000000000000000
	movi.2d	v22, #0000000000000000
	movi.2d	v23, #0000000000000000
	movi.2d	v7, #0000000000000000
	movi.2d	v16, #0000000000000000
	movi.2d	v3, #0000000000000000
	mov	x6, x22
	movi.2d	v5, #0000000000000000
LBB1_11:                                ;   Parent Loop BB1_8 Depth=1
                                        ;     Parent Loop BB1_10 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldp	q24, q25, [x3, #-32]
	ldp	q26, q27, [x3]
	ld1r.4s	{ v28 }, [x6], #4
	fmla.4s	v23, v28, v24
	fmla.4s	v22, v28, v25
	fmla.4s	v21, v28, v26
	fmla.4s	v20, v28, v27
	ldr	s28, [x28, x19, lsl #2]
	fmla.4s	v19, v24, v28[0]
	fmla.4s	v18, v25, v28[0]
	fmla.4s	v17, v26, v28[0]
	fmla.4s	v6, v27, v28[0]
	ldr	s28, [x28, x13]
	fmla.4s	v4, v24, v28[0]
	fmla.4s	v2, v25, v28[0]
	fmla.4s	v1, v26, v28[0]
	fmla.4s	v0, v27, v28[0]
	ldr	s28, [x28, x14]
	fmla.4s	v7, v24, v28[0]
	fmla.4s	v16, v25, v28[0]
	fmla.4s	v3, v26, v28[0]
	fmla.4s	v5, v27, v28[0]
	add	x3, x3, x8
	mov	x28, x6
	subs	x20, x20, #1
	b.ne	LBB1_11
; %bb.12:                               ;   in Loop: Header=BB1_10 Depth=2
	add	x3, x26, x17, lsl #2
	stp	q23, q22, [x3]
	stp	q21, q20, [x3, #32]
	add	x6, x3, x8
	stp	q19, q18, [x6]
	stp	q17, q6, [x6, #32]
	add	x6, x3, x15
	stp	q4, q2, [x6]
	stp	q1, q0, [x6, #32]
	add	x3, x3, x16
	stp	q7, q16, [x3]
	add	x17, x17, #16
	add	x23, x23, #64
	stp	q3, q5, [x3, #32]
	cmp	x17, x11
	b.lo	LBB1_10
LBB1_13:                                ;   in Loop: Header=BB1_8 Depth=1
	ldr	x17, [sp, #48]                  ; 8-byte Folded Reload
	mov	x3, x11
	cmp	x11, x12
	b.hs	LBB1_17
LBB1_14:                                ;   Parent Loop BB1_8 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_15 Depth 3
	mov	x6, #0                          ; =0x0
	movi.2d	v0, #0000000000000000
	mov	x20, x17
	movi.2d	v1, #0000000000000000
	movi.2d	v2, #0000000000000000
	movi.2d	v3, #0000000000000000
LBB1_15:                                ;   Parent Loop BB1_8 Depth=1
                                        ;     Parent Loop BB1_14 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	q4, [x20]
	ldr	s5, [x22, x6, lsl #2]
	fmla.4s	v3, v4, v5[0]
	ldr	s5, [x30, x6, lsl #2]
	fmla.4s	v2, v4, v5[0]
	ldr	s5, [x2, x6, lsl #2]
	fmla.4s	v1, v4, v5[0]
	ldr	s5, [x1, x6, lsl #2]
	fmla.4s	v0, v4, v5[0]
	add	x6, x6, #1
	add	x20, x20, x8
	cmp	x19, x6
	b.ne	LBB1_15
; %bb.16:                               ;   in Loop: Header=BB1_14 Depth=2
	add	x6, x26, x3, lsl #2
	str	q3, [x6]
	str	q2, [x6, x8]
	str	q1, [x6, x15]
	str	q0, [x6, x16]
	add	x3, x3, #4
	add	x17, x17, #16
	cmp	x3, x12
	b.lo	LBB1_14
LBB1_17:                                ;   in Loop: Header=BB1_8 Depth=1
	cmp	x21, x12
	b.eq	LBB1_7
; %bb.18:                               ;   in Loop: Header=BB1_8 Depth=1
	mov	x3, #0                          ; =0x0
	mul	x17, x10, x19
	ldp	x0, x6, [sp, #16]               ; 16-byte Folded Reload
	add	x17, x6, x17, lsl #2
	mov	x6, x0
LBB1_19:                                ;   Parent Loop BB1_8 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_20 Depth 3
	ldr	s0, [x17, x3, lsl #2]
	mov	x20, x12
LBB1_20:                                ;   Parent Loop BB1_8 Depth=1
                                        ;     Parent Loop BB1_19 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x6, x20, lsl #2]
	ldr	s2, [x27, x20, lsl #2]
	fmadd	s1, s0, s1, s2
	str	s1, [x27, x20, lsl #2]
	add	x20, x20, #1
	cmp	x21, x20
	b.ne	LBB1_20
; %bb.21:                               ;   in Loop: Header=BB1_19 Depth=2
	add	x3, x3, #1
	add	x6, x6, x8
	cmp	x3, x19
	b.ne	LBB1_19
; %bb.22:                               ;   in Loop: Header=BB1_8 Depth=1
	mov	x3, #0                          ; =0x0
	add	x6, x17, x19, lsl #2
	mov	x20, x0
LBB1_23:                                ;   Parent Loop BB1_8 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_24 Depth 3
	ldr	s0, [x6, x3, lsl #2]
	mov	x23, x12
LBB1_24:                                ;   Parent Loop BB1_8 Depth=1
                                        ;     Parent Loop BB1_23 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x20, x23, lsl #2]
	ldr	s2, [x5, x23, lsl #2]
	fmadd	s1, s0, s1, s2
	str	s1, [x5, x23, lsl #2]
	add	x23, x23, #1
	cmp	x21, x23
	b.ne	LBB1_24
; %bb.25:                               ;   in Loop: Header=BB1_23 Depth=2
	add	x3, x3, #1
	add	x20, x20, x8
	cmp	x3, x19
	b.ne	LBB1_23
; %bb.26:                               ;   in Loop: Header=BB1_8 Depth=1
	mov	x3, #0                          ; =0x0
	add	x6, x17, x13
	mov	x20, x0
LBB1_27:                                ;   Parent Loop BB1_8 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_28 Depth 3
	ldr	s0, [x6, x3, lsl #2]
	mov	x23, x12
LBB1_28:                                ;   Parent Loop BB1_8 Depth=1
                                        ;     Parent Loop BB1_27 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x20, x23, lsl #2]
	ldr	s2, [x7, x23, lsl #2]
	fmadd	s1, s0, s1, s2
	str	s1, [x7, x23, lsl #2]
	add	x23, x23, #1
	cmp	x21, x23
	b.ne	LBB1_28
; %bb.29:                               ;   in Loop: Header=BB1_27 Depth=2
	add	x3, x3, #1
	add	x20, x20, x8
	cmp	x3, x19
	b.ne	LBB1_27
; %bb.30:                               ;   in Loop: Header=BB1_8 Depth=1
	mov	x3, #0                          ; =0x0
	add	x17, x17, x14
	ldr	x6, [sp, #8]                    ; 8-byte Folded Reload
LBB1_31:                                ;   Parent Loop BB1_8 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_32 Depth 3
	ldr	s0, [x17, x3, lsl #2]
	mov	x20, x6
	mov	x23, x25
	mov	x26, x24
LBB1_32:                                ;   Parent Loop BB1_8 Depth=1
                                        ;     Parent Loop BB1_31 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x20], #4
	ldr	s2, [x27, x23]
	fmadd	s1, s0, s1, s2
	str	s1, [x27, x23]
	add	x23, x23, #4
	subs	x26, x26, #1
	b.ne	LBB1_32
; %bb.33:                               ;   in Loop: Header=BB1_31 Depth=2
	add	x3, x3, #1
	add	x6, x6, x8
	cmp	x3, x19
	b.ne	LBB1_31
	b	LBB1_7
LBB1_34:
	mov	x9, #0                          ; =0x0
	add	x10, x23, #8
	lsl	x11, x19, #2
	b	LBB1_36
LBB1_35:                                ;   in Loop: Header=BB1_36 Depth=1
	add	x9, x9, #1
	add	x22, x22, x11
	cmp	x9, x20
	b.eq	LBB1_42
LBB1_36:                                ; =>This Loop Header: Depth=1
                                        ;     Child Loop BB1_38 Depth 2
	mul	x12, x9, x21
	add	x12, x0, x12, lsl #2
	ldr	s0, [x12]
	mov	x13, x22
	mov	x14, x10
	mov	x15, x19
	b	LBB1_38
LBB1_37:                                ;   in Loop: Header=BB1_38 Depth=2
	add	x14, x14, x8
	subs	x15, x15, #1
	b.eq	LBB1_35
LBB1_38:                                ;   Parent Loop BB1_36 Depth=1
                                        ; =>  This Inner Loop Header: Depth=2
	ldr	s1, [x13], #4
	ldur	s2, [x14, #-8]
	fmadd	s0, s1, s2, s0
	str	s0, [x12]
	cmp	x21, #1
	b.eq	LBB1_37
; %bb.39:                               ;   in Loop: Header=BB1_38 Depth=2
	ldur	s2, [x14, #-4]
	ldr	s3, [x12, #4]
	fmadd	s2, s1, s2, s3
	str	s2, [x12, #4]
	cmp	x21, #2
	b.eq	LBB1_37
; %bb.40:                               ;   in Loop: Header=BB1_38 Depth=2
	ldr	s2, [x14]
	ldr	s3, [x12, #8]
	fmadd	s1, s1, s2, s3
	str	s1, [x12, #8]
	b	LBB1_37
LBB1_41:
	ldr	x7, [sp]                        ; 8-byte Folded Reload
	cmp	x9, x7
	ldp	x5, x20, [sp, #16]              ; 16-byte Folded Reload
	b.ne	LBB1_43
LBB1_42:
	ldp	x29, x30, [sp, #144]            ; 16-byte Folded Reload
	ldp	x20, x19, [sp, #128]            ; 16-byte Folded Reload
	ldp	x22, x21, [sp, #112]            ; 16-byte Folded Reload
	ldp	x24, x23, [sp, #96]             ; 16-byte Folded Reload
	ldp	x26, x25, [sp, #80]             ; 16-byte Folded Reload
	ldp	x28, x27, [sp, #64]             ; 16-byte Folded Reload
	add	sp, sp, #160
	ret
LBB1_43:
	and	x10, x21, #0xfffffffffffffffc
	ands	x11, x21, #0xfffffffffffffff0
	b.eq	LBB1_59
; %bb.44:
	lsr	x17, x7, #2
	mul	x12, x19, x17
	add	x12, x20, x12, lsl #4
	lsl	x13, x19, #2
	add	x14, x5, #32
	and	x15, x8, #0xffffffffffffffc0
	add	x15, x5, x15
	sub	x16, x21, x10
	mul	x17, x21, x17
	and	x1, x8, #0xfffffffffffffff0
	add	x17, x1, x17, lsl #4
	add	x17, x0, x17
	add	x1, x5, x1
	b	LBB1_46
LBB1_45:                                ;   in Loop: Header=BB1_46 Depth=1
	add	x9, x9, #1
	add	x12, x12, x13
	add	x17, x17, x8
	cmp	x9, x7
	b.hs	LBB1_42
LBB1_46:                                ; =>This Loop Header: Depth=1
                                        ;     Child Loop BB1_47 Depth 2
                                        ;       Child Loop BB1_48 Depth 3
                                        ;     Child Loop BB1_51 Depth 2
                                        ;       Child Loop BB1_52 Depth 3
                                        ;     Child Loop BB1_56 Depth 2
                                        ;       Child Loop BB1_57 Depth 3
	mov	x22, #0                         ; =0x0
	mul	x2, x9, x19
	add	x2, x20, x2, lsl #2
	mul	x3, x9, x21
	add	x3, x0, x3, lsl #2
	mov	x4, x14
LBB1_47:                                ;   Parent Loop BB1_46 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_48 Depth 3
	mov	x5, #0                          ; =0x0
	movi.2d	v0, #0000000000000000
	mov	x6, x4
	movi.2d	v1, #0000000000000000
	movi.2d	v2, #0000000000000000
	movi.2d	v3, #0000000000000000
LBB1_48:                                ;   Parent Loop BB1_46 Depth=1
                                        ;     Parent Loop BB1_47 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldp	q4, q5, [x6, #-32]
	ldp	q6, q7, [x6]
	ldr	s16, [x12, x5, lsl #2]
	fmla.4s	v0, v4, v16[0]
	fmla.4s	v1, v5, v16[0]
	fmla.4s	v2, v6, v16[0]
	fmla.4s	v3, v7, v16[0]
	add	x5, x5, #1
	add	x6, x6, x8
	cmp	x19, x5
	b.ne	LBB1_48
; %bb.49:                               ;   in Loop: Header=BB1_47 Depth=2
	add	x5, x3, x22, lsl #2
	stp	q0, q1, [x5]
	stp	q2, q3, [x5, #32]
	add	x22, x22, #16
	add	x4, x4, #64
	cmp	x22, x11
	b.lo	LBB1_47
; %bb.50:                               ;   in Loop: Header=BB1_46 Depth=1
	mov	x22, x15
	mov	x4, x11
	cmp	x11, x10
	b.hs	LBB1_54
LBB1_51:                                ;   Parent Loop BB1_46 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_52 Depth 3
	mov	x5, #0                          ; =0x0
	movi.2d	v0, #0000000000000000
	mov	x6, x22
LBB1_52:                                ;   Parent Loop BB1_46 Depth=1
                                        ;     Parent Loop BB1_51 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	q1, [x6]
	ldr	s2, [x12, x5, lsl #2]
	fmla.4s	v0, v1, v2[0]
	add	x5, x5, #1
	add	x6, x6, x8
	cmp	x19, x5
	b.ne	LBB1_52
; %bb.53:                               ;   in Loop: Header=BB1_51 Depth=2
	lsl	x5, x4, #2
	str	q0, [x3, x5]
	add	x4, x4, #4
	add	x22, x22, #16
	cmp	x4, x10
	b.lo	LBB1_51
LBB1_54:                                ;   in Loop: Header=BB1_46 Depth=1
	cmp	x21, x10
	b.eq	LBB1_45
; %bb.55:                               ;   in Loop: Header=BB1_46 Depth=1
	mov	x22, #0                         ; =0x0
	mov	x3, x1
LBB1_56:                                ;   Parent Loop BB1_46 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_57 Depth 3
	ldr	s0, [x2, x22, lsl #2]
	mov	x4, x3
	mov	x5, x17
	mov	x6, x16
LBB1_57:                                ;   Parent Loop BB1_46 Depth=1
                                        ;     Parent Loop BB1_56 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x4], #4
	ldr	s2, [x5]
	fmadd	s1, s0, s1, s2
	str	s1, [x5], #4
	subs	x6, x6, #1
	b.ne	LBB1_57
; %bb.58:                               ;   in Loop: Header=BB1_56 Depth=2
	add	x22, x22, #1
	add	x3, x3, x8
	cmp	x22, x19
	b.ne	LBB1_56
	b	LBB1_45
LBB1_59:
	cmp	x11, x10
	b.hs	LBB1_67
; %bb.60:
	subs	x11, x21, x10
	b.ne	LBB1_73
; %bb.61:
	lsr	x10, x7, #2
	mul	x10, x19, x10
	add	x10, x20, x10, lsl #4
	lsl	x11, x19, #2
LBB1_62:                                ; =>This Loop Header: Depth=1
                                        ;     Child Loop BB1_63 Depth 2
                                        ;       Child Loop BB1_64 Depth 3
	mov	x12, #0                         ; =0x0
	mul	x13, x9, x21
	add	x13, x0, x13, lsl #2
	mov	x14, x5
LBB1_63:                                ;   Parent Loop BB1_62 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_64 Depth 3
	movi.2d	v0, #0000000000000000
	mov	x15, x14
	mov	x16, x10
	mov	x17, x19
LBB1_64:                                ;   Parent Loop BB1_62 Depth=1
                                        ;     Parent Loop BB1_63 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	q1, [x15]
	ldr	s2, [x16], #4
	fmla.4s	v0, v1, v2[0]
	add	x15, x15, x8
	subs	x17, x17, #1
	b.ne	LBB1_64
; %bb.65:                               ;   in Loop: Header=BB1_63 Depth=2
	lsl	x15, x12, #2
	str	q0, [x13, x15]
	add	x12, x12, #4
	add	x14, x14, #16
	cmp	x12, x21
	b.lo	LBB1_63
; %bb.66:                               ;   in Loop: Header=BB1_62 Depth=1
	add	x9, x9, #1
	add	x10, x10, x11
	cmp	x9, x7
	b.lo	LBB1_62
	b	LBB1_42
LBB1_67:
	sub	x10, x21, x10
	lsr	x11, x7, #2
	mul	x11, x21, x11
	and	x12, x8, #0xfffffffffffffff0
	add	x11, x12, x11, lsl #4
	add	x11, x0, x11
	add	x12, x5, x12
LBB1_68:                                ; =>This Loop Header: Depth=1
                                        ;     Child Loop BB1_69 Depth 2
                                        ;       Child Loop BB1_70 Depth 3
	mov	x13, #0                         ; =0x0
	mul	x14, x9, x19
	add	x14, x20, x14, lsl #2
	mov	x15, x12
LBB1_69:                                ;   Parent Loop BB1_68 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_70 Depth 3
	ldr	s0, [x14, x13, lsl #2]
	mov	x16, x15
	mov	x17, x11
	mov	x0, x10
LBB1_70:                                ;   Parent Loop BB1_68 Depth=1
                                        ;     Parent Loop BB1_69 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x16], #4
	ldr	s2, [x17]
	fmadd	s1, s0, s1, s2
	str	s1, [x17], #4
	subs	x0, x0, #1
	b.ne	LBB1_70
; %bb.71:                               ;   in Loop: Header=BB1_69 Depth=2
	add	x13, x13, #1
	add	x15, x15, x8
	cmp	x13, x19
	b.ne	LBB1_69
; %bb.72:                               ;   in Loop: Header=BB1_68 Depth=1
	add	x9, x9, #1
	add	x11, x11, x8
	cmp	x9, x7
	b.lo	LBB1_68
	b	LBB1_42
LBB1_73:
	lsr	x14, x7, #2
	mul	x12, x19, x14
	add	x12, x20, x12, lsl #4
	lsl	x13, x19, #2
	mul	x14, x21, x14
	and	x15, x8, #0xfffffffffffffff0
	add	x14, x15, x14, lsl #4
	add	x14, x0, x14
	add	x15, x5, x15
LBB1_74:                                ; =>This Loop Header: Depth=1
                                        ;     Child Loop BB1_75 Depth 2
                                        ;       Child Loop BB1_76 Depth 3
                                        ;     Child Loop BB1_79 Depth 2
                                        ;       Child Loop BB1_80 Depth 3
	mov	x17, #0                         ; =0x0
	mul	x16, x9, x19
	add	x16, x20, x16, lsl #2
	mul	x1, x9, x21
	add	x4, x0, x1, lsl #2
	mov	x1, x5
LBB1_75:                                ;   Parent Loop BB1_74 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_76 Depth 3
	mov	x2, #0                          ; =0x0
	movi.2d	v0, #0000000000000000
	mov	x3, x1
LBB1_76:                                ;   Parent Loop BB1_74 Depth=1
                                        ;     Parent Loop BB1_75 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	q1, [x3]
	ldr	s2, [x12, x2, lsl #2]
	fmla.4s	v0, v1, v2[0]
	add	x2, x2, #1
	add	x3, x3, x8
	cmp	x19, x2
	b.ne	LBB1_76
; %bb.77:                               ;   in Loop: Header=BB1_75 Depth=2
	lsl	x2, x17, #2
	str	q0, [x4, x2]
	add	x17, x17, #4
	add	x1, x1, #16
	cmp	x17, x10
	b.lo	LBB1_75
; %bb.78:                               ;   in Loop: Header=BB1_74 Depth=1
	mov	x17, #0                         ; =0x0
	mov	x4, x15
LBB1_79:                                ;   Parent Loop BB1_74 Depth=1
                                        ; =>  This Loop Header: Depth=2
                                        ;       Child Loop BB1_80 Depth 3
	ldr	s0, [x16, x17, lsl #2]
	mov	x1, x4
	mov	x2, x14
	mov	x3, x11
LBB1_80:                                ;   Parent Loop BB1_74 Depth=1
                                        ;     Parent Loop BB1_79 Depth=2
                                        ; =>    This Inner Loop Header: Depth=3
	ldr	s1, [x1], #4
	ldr	s2, [x2]
	fmadd	s1, s0, s1, s2
	str	s1, [x2], #4
	subs	x3, x3, #1
	b.ne	LBB1_80
; %bb.81:                               ;   in Loop: Header=BB1_79 Depth=2
	add	x17, x17, #1
	add	x4, x4, x8
	cmp	x17, x19
	b.ne	LBB1_79
; %bb.82:                               ;   in Loop: Header=BB1_74 Depth=1
	add	x9, x9, #1
	add	x12, x12, x13
	add	x14, x14, x8
	cmp	x9, x7
	b.lo	LBB1_74
	b	LBB1_42
LBB1_83:
	mov	w0, #16                         ; =0x10
	bl	___cxa_allocate_exception
	mov	x19, x0
Ltmp3:
Lloh2:
	adrp	x1, l_.str@PAGE
Lloh3:
	add	x1, x1, l_.str@PAGEOFF
	bl	__ZNSt16invalid_argumentC1B9nqe210106EPKc
Ltmp4:
; %bb.84:
	mov	x0, x19
	bl	__ZN9inference11matmul_neonERKNS_6MatrixES2_.cold.1
LBB1_85:
Ltmp5:
	mov	x20, x0
	mov	x0, x19
	bl	___cxa_free_exception
	mov	x0, x20
	bl	__Unwind_Resume
	.loh AdrpAdd	Lloh2, Lloh3
Lfunc_end1:
	.cfi_endproc
	.section	__TEXT,__gcc_except_tab
	.p2align	2, 0x0
GCC_except_table1:
Lexception1:
	.byte	255                             ; @LPStart Encoding = omit
	.byte	255                             ; @TType Encoding = omit
	.byte	1                               ; Call site Encoding = uleb128
	.uleb128 Lcst_end1-Lcst_begin1
Lcst_begin1:
	.uleb128 Lfunc_begin1-Lfunc_begin1      ; >> Call Site 1 <<
	.uleb128 Ltmp3-Lfunc_begin1             ;   Call between Lfunc_begin1 and Ltmp3
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp3-Lfunc_begin1             ; >> Call Site 2 <<
	.uleb128 Ltmp4-Ltmp3                    ;   Call between Ltmp3 and Ltmp4
	.uleb128 Ltmp5-Lfunc_begin1             ;     jumps to Ltmp5
	.byte	0                               ;   On action: cleanup
	.uleb128 Ltmp4-Lfunc_begin1             ; >> Call Site 3 <<
	.uleb128 Lfunc_end1-Ltmp4               ;   Call between Ltmp4 and Lfunc_end1
	.byte	0                               ;     has no landing pad
	.byte	0                               ;   On action: cleanup
Lcst_end1:
	.p2align	2, 0x0
                                        ; -- End function
	.section	__TEXT,__text,regular,pure_instructions
	.private_extern	__ZNSt16invalid_argumentC1B9nqe210106EPKc ; -- Begin function _ZNSt16invalid_argumentC1B9nqe210106EPKc
	.globl	__ZNSt16invalid_argumentC1B9nqe210106EPKc
	.weak_def_can_be_hidden	__ZNSt16invalid_argumentC1B9nqe210106EPKc
	.p2align	2
__ZNSt16invalid_argumentC1B9nqe210106EPKc: ; @_ZNSt16invalid_argumentC1B9nqe210106EPKc
	.cfi_startproc
; %bb.0:
	stp	x29, x30, [sp, #-16]!           ; 16-byte Folded Spill
	mov	x29, sp
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
	bl	__ZNSt11logic_errorC2EPKc
Lloh4:
	adrp	x8, __ZTVSt16invalid_argument@GOTPAGE
Lloh5:
	ldr	x8, [x8, __ZTVSt16invalid_argument@GOTPAGEOFF]
	add	x8, x8, #16
	str	x8, [x0]
	ldp	x29, x30, [sp], #16             ; 16-byte Folded Reload
	ret
	.loh AdrpLdrGot	Lloh4, Lloh5
	.cfi_endproc
                                        ; -- End function
	.p2align	2                               ; -- Begin function _ZN9inference6detail21matmul_ikj_contiguousERKNS_6MatrixES3_.cold.1
__ZN9inference6detail21matmul_ikj_contiguousERKNS_6MatrixES3_.cold.1: ; @_ZN9inference6detail21matmul_ikj_contiguousERKNS_6MatrixES3_.cold.1
	.cfi_startproc
; %bb.0:
	stp	x29, x30, [sp, #-16]!           ; 16-byte Folded Spill
	mov	x29, sp
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
	bl	_OUTLINED_FUNCTION_0
	.cfi_endproc
                                        ; -- End function
	.p2align	2                               ; -- Begin function _ZN9inference11matmul_neonERKNS_6MatrixES2_.cold.1
__ZN9inference11matmul_neonERKNS_6MatrixES2_.cold.1: ; @_ZN9inference11matmul_neonERKNS_6MatrixES2_.cold.1
	.cfi_startproc
; %bb.0:
	stp	x29, x30, [sp, #-16]!           ; 16-byte Folded Spill
	mov	x29, sp
	.cfi_def_cfa w29, 16
	.cfi_offset w30, -8
	.cfi_offset w29, -16
	bl	_OUTLINED_FUNCTION_0
	.cfi_endproc
                                        ; -- End function
	.p2align	2                               ; -- Begin function OUTLINED_FUNCTION_0
_OUTLINED_FUNCTION_0:                   ; @OUTLINED_FUNCTION_0 Thunk
	.cfi_startproc
; %bb.0:
	adrp	x1, __ZTISt16invalid_argument@GOTPAGE
	ldr	x1, [x1, __ZTISt16invalid_argument@GOTPAGEOFF]
	adrp	x2, __ZNSt16invalid_argumentD1Ev@GOTPAGE
	ldr	x2, [x2, __ZNSt16invalid_argumentD1Ev@GOTPAGEOFF]
	b	___cxa_throw
	.cfi_endproc
                                        ; -- End function
	.section	__TEXT,__cstring,cstring_literals
l_.str:                                 ; @.str
	.asciz	"Columns of first matrix must match rows of second matrix"

.subsections_via_symbols

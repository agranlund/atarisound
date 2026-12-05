//-------------------------------------------------------------------------------------
// mxPlay startup / glue
//
// mxPlay is using gcc calling convention
//-------------------------------------------------------------------------------------
#ifdef PLUGIN_MXP

    .global _mx_plugin
    .global _mx_parameter

_mx_plugin:
    .dc.b   'M','X','P','2'
_mx_parameter:
    ds.l    1
_mx_callbacks:
    dc.l    mxp_asm_register_module
    dc.l    mxp_asm_get_playtime
    dc.l    mxp_asm_get_songs
    dc.l    mxp_asm_init
    dc.l    mxp_asm_set
    dc.l    mxp_asm_feed
    dc.l    mxp_asm_unset
    dc.l    mxp_asm_unregister_module
    dc.l    mxp_asm_pause
    dc.l    mxp_asm_mute
    dc.l    _mx_info
    dc.l    _mx_extensions
    dc.l    _mx_settings

_mx_vars:
    ds.l    1


mxp_asm_register_module:
    bsr     plg_super_enter
    jsr     _mx_register_module
    bsr     plg_super_leave
    rts

mxp_asm_get_playtime:
    bsr     plg_super_enter
    jsr     _mx_get_playtime
    bsr     plg_super_leave
    rts

mxp_asm_get_songs:
    bsr     plg_super_enter
    jsr     _mx_get_songs
    bsr     plg_super_leave
    rts

mxp_asm_init:
    bsr     plg_super_enter
    jsr     _mx_init
    bsr     plg_super_leave
    rts

mxp_asm_set:
    bsr     plg_super_enter
    jsr     _mx_set
    bsr     plg_super_leave
    rts

mxp_asm_feed:
    bsr     plg_super_enter
    jsr     _mx_feed
    bsr     plg_super_leave
    cmp.l   #1,d0
    bne.b   1f
    jsr     _plg_work
    moveq.l #1,d0
1:  rts

mxp_asm_unset:
    bsr     plg_super_enter
    jsr     _mx_unset
    bsr     plg_super_leave
    rts

mxp_asm_unregister_module:
    bsr     plg_super_enter
    jsr     _mx_unregister_module
    bsr     plg_super_leave
    rts

mxp_asm_pause:
    bsr     plg_super_enter
    jsr     _mx_pause
    bsr     plg_super_leave
    rts

mxp_asm_mute:
    bsr     plg_super_enter
    jsr     _mx_mute
    bsr     plg_super_leave
    rts

#endif //PLUGIN_MXP

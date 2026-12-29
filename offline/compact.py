from pathlib import Path
import re
def patch(name,*pairs):
 f=Path('decoder/ih264d_'+name)
 s=f.read_text()
 for a,b in pairs:
    assert a in s,(name,a)
    s=s.replace(a,b)
 f.write_text('/* R11 rx15: bounded single-thread CarPlay decode, no per-picture metadata export. */\n'+s)
patch('structs.h',('sei s_sei_pic;','/* Picture metadata is not exported. */'))
patch('parse_slice.c',('memcpy(&ps_cur_pic->s_sei_pic, ps_dec->ps_sei, sizeof(sei));',''),('ps_dec->ps_parse_cur_slice++;','if(ps_dec->u2_cur_slice_num>=62)return ERROR_INV_SLICE_HDR_T;\n        ps_dec->ps_parse_cur_slice++;'))
patch('parse_pslice.c',('ps_dec->ps_parse_cur_slice++;','if(ps_dec->u2_cur_slice_num>=62)return ERROR_INV_SLICE_HDR_T;\n        ps_dec->ps_parse_cur_slice++;'))
patch('utils.c',('ps_dec->pv_disp_sei_params = &pic_buf->s_sei_pic;', 'ps_dec->pv_disp_sei_params = ps_dec->ps_sei;'),('size *= u4_total_mbs;\n    size += sizeof(dec_slice_struct_t) * u4_total_mbs;', 'size *= 64;\n    size += sizeof(dec_slice_struct_t) * 64;'),('pu1_buf += sizeof(dec_slice_struct_t) * u4_total_mbs;', 'pu1_buf += sizeof(dec_slice_struct_t) * 64;'))
patch('defs.h',('MAX_NUM_PIC_PARAMS 256','MAX_NUM_PIC_PARAMS 16'),('MASK_ERR_PIC_SET_ID   (0xFFFFFF00)','MASK_ERR_PIC_SET_ID   (0xFFFFFFF0)'),('MAX_NUM_SEQ_PARAMS 32','MAX_NUM_SEQ_PARAMS 8'),('MASK_ERR_SEQ_SET_ID   (0xFFFFFFE0)','MASK_ERR_SEQ_SET_ID   (0xFFFFFFF8)'))
patch('api.c',('ps_dec->u4_static_bits_buf_size = 256000;', 'ps_dec->u4_static_bits_buf_size = 4096;'),('size = MAX(256000, ps_dec->u2_pic_wd * ps_dec->u2_pic_ht * 3 / 2);','size = 131072 + 128;'))
# Derive (m,n) pairs by matching each 52-element column and verify every byte.
f=Path('decoder/ih264d_cabac_init_tables.c')
s=f.read_text()
start=s.index('const UWORD8 gau1_ih264d_cabac_ctxt_init_table')
vals=list(map(int,re.findall(r'\d+',s[s.index('=',start):s.index('};',start)])))
assert len(vals)==95680,len(vals)
def val(m,n,q):
 v=max(1,min(126,(m*q//16)+n))
 return 63-v if v<64 else v
keys={tuple(val(m,n,q) for q in range(52)):(m,n) for m in range(-128,128) for n in range(-128,128)}
rows=[]
for i in range(4):
 row=[]
 for j in range(460):
    key=tuple(vals[(i*52+q)*460+j] for q in range(52))
    m,n=keys[key]
    assert all(val(m,n,q)==key[q] for q in range(52))
    row.append('{%d,%d}'%(m,n))
 rows.append('{\n'+',\n'.join(row)+'\n}')
f.write_text('/* R11 rx15: losslessly reconstructed CABAC initialization parameters. */\n'+s[:start]+'const signed char r15_mn[4][460][2]={\n'+',\n'.join(rows)+'};\n#endif\n')
patch('tables.h',('extern const UWORD8 gau1_ih264d_cabac_ctxt_init_table[NUM_CAB_INIT_IDC_PLUS_ONE][QP_RANGE][NUM_CABAC_CTXTS];','extern const signed char r15_mn[4][460][2];'))
patch('cabac.c',('''memcpy(p_cabac_ctxt_table_t,
           gau1_ih264d_cabac_ctxt_init_table[u1_cabac_init_Idc][u1_qp_y],
           NUM_CABAC_CTXTS * sizeof(bin_ctxt_model_t));''','''{
 unsigned k;
 for(k=0;k<460;k++){
  const signed char *mn=r15_mn[u1_cabac_init_Idc][k];
  int v=((mn[0]*(int)u1_qp_y)>>4)+mn[1];
  if(v<1)v=1;
  if(v>126)v=126;
  ((UWORD8 *)p_cabac_ctxt_table_t)[k]=(v<64?63-v:v);
 }
}'''))
print('95680 CABAC entries verified')


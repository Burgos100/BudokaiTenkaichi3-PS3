!!ARBfp1.0
OPTION NV_fragment_program2;
# smooth.fp for less than half the RSX's time (rsx_fast_smooth): in half precision, which takes half the room in the registers
# and leaves two instructions to a cycle; green alone for the brightness, as FXAA itself does on this console; and the range is
# that of the four corners. Only the places looked at are whole numbers.
# R0 is the result too, and H0 and H1 are in it. cgcomp loses a DIV, and a half as what RCP reads.
# in_col.x: the inner places' share of the outer ones' distance; z: 1/4; w: 1/2; in_func as in smooth.fp.
#profile fp40
#program main
#var float4 in_stq : $vin.TEXCOORD0 : TEX0 : 0 : 1
#var float4 in_col : $vin.TEXCOORD1 : TEX1 : 1 : 1
#var float4 in_func : $vin.TEXCOORD2 : TEX2 : 2 : 1
#var float4 out_col : $vout.COLOR : COL : 3 : 1
#var sampler2D tex : TEXUNIT0 : texunit 0 : 4 : 1
SHORT TEMP H2;
SHORT TEMP H3;
SHORT TEMP H4;
SHORT TEMP H5;
SHORT TEMP H6;
TEMP R0;
MOVH H5, fragment.texcoord[2];
ADDR R0.xy, fragment.texcoord[0], -H5;
ADDR R0.zw, fragment.texcoord[0].xyxy, H5.xyxy;
TEX H4, R0.xyxy, texture[0], 2D;
MOVH H6.x, H4.y;
TEX H4, R0.zyzy, texture[0], 2D;
MOVH H6.y, H4.y;
TEX H4, R0.xwxw, texture[0], 2D;
MOVH H6.z, H4.y;
TEX H4, R0.zwzw, texture[0], 2D;
MOVH H6.w, H4.y;
ADDH H2.xy, H6, -H6.wzwz;
ADDH H4.x, -H2.x, -H2.y;
ADDH H4.y, H2.x, -H2.y;
MAXH H4.zw, H4.xyxy, -H4.xyxy;
MINH H4.z, H4.z, H4.w;
ADDH H4.z, H4.z, H4.z;
DP4H H4.w, H6, H5.z;
MULH H2.z, H5.z, H5.z;
MADH H4.z, H2.z, H5.w, H4.z;
ADDR R0.x, H4.z, H4.w;
RCPR R0.x, R0.x;
MULR R0.xy, H4, R0.x;
MINR R0.xy, R0, H5.w;
MAXR R0.xy, R0, -H5.w;
MULH H4.xy, R0, H5;
MINH H2.xy, H6, H6.zwzw;
MINH H2.x, H2.x, H2.y;
MAXH H2.zw, H6.xyxy, H6.zwzw;
MAXH H2.y, H2.z, H2.w;
MOVH H5, fragment.texcoord[1];
MULH H4.zw, H4.xyxy, H5.x;
ADDR R0.xy, fragment.texcoord[0], H4.zwzw;
ADDR R0.zw, fragment.texcoord[0].xyxy, -H4.zwzw;
TEX H3, R0.xyxy, texture[0], 2D;
TEX H6, R0.zwzw, texture[0], 2D;
ADDH H3, H3, H6;
ADDR R0.xy, fragment.texcoord[0], H4;
ADDR R0.zw, fragment.texcoord[0].xyxy, -H4.xyxy;
TEX H6, R0.xyxy, texture[0], 2D;
TEX H4, R0.zwzw, texture[0], 2D;
ADDH H6, H6, H4;
ADDH H6, H6, H3;
MULH H6, H6, H5.z;
MULH H3, H3, H5.w;
SLTH H2.z, H6.y, H2.x;
SLTH H2.w, H2.y, H6.y;
ADDH H2.z, H2.z, H2.w;
ADDH H3, H3, -H6;
MADR result.color.xyz, H3, H2.z, H6;
MOVR result.color.w, fragment.texcoord[0].z;
END

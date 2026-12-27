!!ARBfp1.0
OPTION NV_fragment_program2;
# edge_glow.fp for less of the RSX's time (rsx_fast_edge): the same picture, in half precision and one register less. There is an outline
# where the least of the four around has less red than the centre.
# R0 is the result too: the table leaves its alpha there. (Its red is compared as
# the others are, rounded to a half.)
#profile fp40
#program main
#var float4 in_stq : $vin.TEXCOORD0 : TEX0 : 0 : 1
#var float4 in_col : $vin.TEXCOORD1 : TEX1 : 1 : 1
#var float4 in_func : $vin.TEXCOORD2 : TEX2 : 2 : 1
#var float4 out_col : $vout.COLOR : COL : 3 : 1
#var sampler2D tex : TEXUNIT0 : texunit 0 : 4 : 1
#var sampler2D table : TEXUNIT1 : texunit 1 : 5 : 1
SHORT TEMP H2;
SHORT TEMP H3;
SHORT TEMP H4;
SHORT TEMP H5;
TEMP R0;
MOVH H2, fragment.texcoord[2];
MOVH H3, fragment.texcoord[1];
MOVR R0, fragment.texcoord[0].xyxy;
ADDR R0.x, R0.x, H2.w;
ADDR R0.z, R0.z, -H2.w;
TEX H4, R0.xyxy, texture[0], 2D;
MADH H4.w, H4.w, H2.y, H2.z;
TEX H5.x, H4.wwww, texture[1], 2D;
TEX H4, R0.zwzw, texture[0], 2D;
MADH H4.w, H4.w, H2.y, H2.z;
TEX H4.x, H4.wwww, texture[1], 2D;
MINH H5.x, H5.x, H4.x;
MULH H3.w, H3.w, H2.w;
MOVR R0, fragment.texcoord[0].xyxy;
ADDR R0.y, R0.y, H3.w;
ADDR R0.w, R0.w, -H3.w;
TEX H4, R0.xyxy, texture[0], 2D;
MADH H4.w, H4.w, H2.y, H2.z;
TEX H4.x, H4.wwww, texture[1], 2D;
MINH H5.x, H5.x, H4.x;
TEX H4, R0.zwzw, texture[0], 2D;
MADH H4.w, H4.w, H2.y, H2.z;
TEX H4.x, H4.wwww, texture[1], 2D;
MINH H5.x, H5.x, H4.x;
TEX H4, fragment.texcoord[0], texture[0], 2D;
MADH H4.w, H4.w, H2.y, H2.z;
TEX R0, H4.wwww, texture[1], 2D;
MOVH H4.w, R0.x;
SLTH H5.x, H5.x, H4.w;
MULH H5.x, H5.x, H2.x;
MADR_SAT result.color.xyz, -H5.x, H3, H4;
END

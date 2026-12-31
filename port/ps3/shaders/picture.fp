!!ARBfp1.0
OPTION NV_fragment_program2;
# short.fp for a picture of the online menus, most of which are shown smaller than they are: four places of the texture in the
# pixel instead of one, by how much of it a pixel covers, and the colours by their alpha. in_stq.z is 1.
#profile fp40
#program main
#var float4 in_stq : $vin.TEXCOORD0 : TEX0 : 0 : 1
#var float4 in_col : $vin.TEXCOORD1 : TEX1 : 1 : 1
#var float4 in_func : $vin.TEXCOORD2 : TEX2 : 2 : 1
#var float4 out_col : $vout.COLOR : COL : 3 : 1
#var sampler2D tex : TEXUNIT0 : texunit 0 : 4 : 1
#const c[0] = 0.25 0.001
PARAM c[1] = { { 0.25, 0.001 } };
TEMP R0;
TEMP R1;
TEMP R2;
TEMP R3;
TEMP R4;
MOV R0, fragment.texcoord[0];
DDX R1.xy, R0;
DDY R2.xy, R0;
ADD R1.xy, |R1|, |R2|;
MUL R1.xy, R1, c[0].x;
ADD R3.xy, R0, R1;
ADD R3.zw, R0.xyxy, -R1.xyxy;
TEX R2, R3.xyxy, texture[0], 2D;
MUL R4.xyz, R2, R2.w;
MOV R4.w, R2.w;
TEX R2, R3.zwzw, texture[0], 2D;
MAD R4.xyz, R2, R2.w, R4;
ADD R4.w, R4.w, R2.w;
TEX R2, R3.xwxw, texture[0], 2D;
MAD R4.xyz, R2, R2.w, R4;
ADD R4.w, R4.w, R2.w;
TEX R2, R3.zyzy, texture[0], 2D;
MAD R4.xyz, R2, R2.w, R4;
ADD R4.w, R4.w, R2.w;
MAX R2.x, R4.w, c[0].y;
RCP R2.x, R2.x;
MUL R0.xyz, R4, R2.x;
MUL R0.w, R4.w, c[0].x;
MOV R1, fragment.texcoord[1];
MAD R1.w, R1.w, fragment.texcoord[2].x, fragment.texcoord[2].y;
MUL result.color, R0, R1;
END

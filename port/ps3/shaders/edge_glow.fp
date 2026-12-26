!!ARBfp1.0
OPTION NV_fragment_program2;
# edge.fp followed by ObjGlow_Draw's alpha table. The centre sample supplies the picture's colour and its table
# lookup also gives the glow's alpha. gs_rsx3d.c edge_glow draws into a separate surface, with blending off.
#profile fp40
#program main
#var float4 in_stq : $vin.TEXCOORD0 : TEX0 : 0 : 1
#var float4 in_col : $vin.TEXCOORD1 : TEX1 : 1 : 1
#var float4 in_func : $vin.TEXCOORD2 : TEX2 : 2 : 1
#var float4 out_col : $vout.COLOR : COL : 3 : 1
#var sampler2D tex : TEXUNIT0 : texunit 0 : 4 : 1
#var sampler2D table : TEXUNIT1 : texunit 1 : 5 : 1
TEMP R0;
TEMP R1;
TEMP R2;
TEMP R3;
MOV R1, fragment.texcoord[0].xyxy;
MOV R2, R1;
ADD R1.x, R1.x, fragment.texcoord[2].w;
ADD R1.z, R1.z, -fragment.texcoord[2].w;
MOV R3.x, fragment.texcoord[1].w;
MAD R2.y, R3.x, fragment.texcoord[2].w, R2.y;
MAD R2.w, -R3.x, fragment.texcoord[2].w, R2.w;
TEX R0, R1.xyxy, texture[0], 2D;
MOV R3.x, R0.w;
TEX R0, R1.zwzw, texture[0], 2D;
MOV R3.y, R0.w;
TEX R0, R2.xyxy, texture[0], 2D;
MOV R3.z, R0.w;
TEX R0, R2.zwzw, texture[0], 2D;
MOV R3.w, R0.w;
MAD R3, R3, fragment.texcoord[2].y, fragment.texcoord[2].z;
TEX R0, fragment.texcoord[0], texture[0], 2D;
MAD R2.x, R0.w, fragment.texcoord[2].y, fragment.texcoord[2].z;
MOV R2.yzw, R0.xxyz;
TEX R0, R3.xxxx, texture[1], 2D;
MOV R1.x, R0.x;
TEX R0, R3.yyyy, texture[1], 2D;
MOV R1.y, R0.x;
TEX R0, R3.zzzz, texture[1], 2D;
MOV R1.z, R0.x;
TEX R0, R3.wwww, texture[1], 2D;
MOV R1.w, R0.x;
TEX R0, R2.xxxx, texture[1], 2D;
SLT R1, R1, R0.xxxx;
DP4_SAT R1.x, R1, R1;
MOV R2.x, fragment.texcoord[2].x;
MUL R1.x, R1.x, R2.x;
MAD_SAT R0.xyz, -R1.x, fragment.texcoord[1], R2.yzww;
MOV result.color, R0;
END

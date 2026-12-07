const float2 resolution : register(b0);

struct SpriteIn {
	float4 transform : TRANSFORM0;
	float2 translation : TRANSFORM1;
	float2 size : TRANSFORM2;
	float2 origin : TRANSFORM3;
	float rotation : TRANSFORM4;
	float4 texRect : TEXCOORD0;
	float4 color : COLOR;
	uint textureId : TEXCOORD1;
	uint vertexId : SV_VertexID;
};

struct VertexOut {
	float4 position : SV_POSITION;
	float2 texCoord : TEXCOORD;
	float4 color : COLOR;
	uint textureId : TEXCOORD1;
};

VertexOut main(SpriteIn sprite) {
	float2 corner = float2(sprite.vertexId & 1, sprite.vertexId >> 1);
	float2 local = (corner - sprite.origin) * sprite.size;
	float sr, cr;
	sincos(sprite.rotation, sr, cr);
	float2 rotated = float2(cr * local.x - sr * local.y, sr * local.x + cr * local.y);
	float2 position = sprite.transform.xy * rotated.x +
	                  sprite.transform.zw * rotated.y + sprite.translation;
	VertexOut vtxOut;
	vtxOut.position = float4((position / resolution) * 2.0 - 1.0, 0.0, 1.0);
	vtxOut.position.y = -vtxOut.position.y;
	vtxOut.texCoord = lerp(sprite.texRect.xy, sprite.texRect.zw, corner);
	vtxOut.color = sprite.color;
	vtxOut.textureId = sprite.textureId;
	return vtxOut;
}

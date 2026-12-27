// Own shader (not the game's): the farthest depth in every 16x16 block of the depth picture. Compiled by far.py into far.inc.
Texture2D<float> t : register(t0); SamplerState s : register(s0);
void vs(float4 p : POSITION, out float4 o : SV_Position, out float2 d : TEXCOORD) { o = float4(p.xy, 0, 1); d = p.zw; }   // z and w carry the size of the depth picture
float ps(float4 p : SV_Position, float2 d : TEXCOORD) : SV_Target {
  float2 b = floor(p.xy) * 16 + 1; float m = 0;
  [unroll] for (int y = 0; y < 8; y++) [unroll] for (int x = 0; x < 8; x++) { float4 g = t.GatherRed(s, min(b + float2(x, y) * 2, d - 1) / d); m = max(m, max(max(g.x, g.y), max(g.z, g.w))); }
  return m; }

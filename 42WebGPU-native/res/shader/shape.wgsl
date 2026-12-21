struct VertexInput {
	@location(0) position: vec3f,
	@location(1) texcoord: vec2f,
	@location(2) normal: vec3f
};


struct VertexOutput {
	@builtin(position) position: vec4f,
	@location(1) texcoord: vec2f,
	@location(2) normal: vec3f,
	@location(3) color: vec4f
};

struct Uniforms {
    projection: mat4x4<f32>,
	view: mat4x4<f32>,
	env: mat4x4<f32>,
    model: mat4x4<f32>,    
	normal: mat4x4<f32>,
	color: vec4<f32>,
	camPos: vec3<f32>,
	lightVP: mat4x4<f32>,
	shadow: mat4x4<f32>,
	lightPos: vec3<f32>
}

@group(0) @binding(0) var<uniform> uniforms : Uniforms;
@group(0) @binding(1) var<storage, read> modelMatrices : array<mat4x4<f32>>;

@group(1) @binding(0) var smplr: sampler;
@group(1) @binding(1) var texture: texture_2d<f32>;

@vertex
fn vs_main(in : VertexInput, @builtin(instance_index) instanceIdx : u32) -> VertexOutput {
    let model = modelMatrices[instanceIdx];
	var out: VertexOutput;
    out.position = uniforms.projection * uniforms.view * model * vec4f(in.position, 1.0);
	out.normal = (model * vec4f(in.normal, 0.0)).xyz;
	out.texcoord = in.texcoord;
	out.color = uniforms.color;
	return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4<f32> {
	let texColor = textureSample(texture, smplr, in.texcoord);
    return texColor * in.color;
}
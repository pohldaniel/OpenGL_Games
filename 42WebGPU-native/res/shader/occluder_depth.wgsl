struct VertexInput {
	@location(0) position: vec3f,
	@location(1) texcoord: vec2f,
	@location(2) normal: vec3f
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

@group(0) @binding(0) var<uniform> uniforms: Uniforms;
@group(0) @binding(1) var<storage, read> modelMatrices : array<mat4x4<f32>>;

@vertex
fn vs_main(in: VertexInput, @builtin(instance_index) instanceIdx: u32) -> @builtin(position) vec4f {	
	let model = modelMatrices[instanceIdx];
	return uniforms.projection * uniforms.view * model * vec4f(in.position, 1.0);
}
struct VertexInput {
	@location(0) position: vec3f,
	@location(1) texcoord: vec2f,
	@location(2) normal: vec3f,
	@location(3) weight: vec4f,
	@location(4) joint: vec4u
};

struct VertexOutput {
	@builtin(position) position: vec4f,
	@location(1) texcoord: vec2f,
	@location(2) normal: vec3f,
	@location(3) color: vec4f,
	@location(4) weight: vec4f,
	@location(5) joint: vec4f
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
};

@group(0) @binding(0) var<uniform> uniforms: Uniforms;
@group(0) @binding(1) var<storage, read> skin: array<mat4x4f>;

@group(1) @binding(0) var smplr: sampler;
@group(1) @binding(1) var texture: texture_2d<f32>;


const MAX_JOINTS : u32 = 96u;

fn get_world_matrix(weight : vec4f, joint : vec4u, baseOffset : u32) -> mat4x4f {
	return skin[baseOffset + joint.x] * weight.x +
           skin[baseOffset + joint.y] * weight.y +
           skin[baseOffset + joint.z] * weight.z +
           skin[baseOffset + joint.w] * weight.w;
}

@vertex
fn vs_main(in: VertexInput, @builtin(instance_index) instanceIdx : u32) -> VertexOutput {
	var out: VertexOutput;
	let baseOffset = instanceIdx * MAX_JOINTS;
	let world = get_world_matrix(in.weight, in.joint, baseOffset);  
	
	out.position = uniforms.projection * uniforms.view * world * vec4f(in.position, 1.0);
	out.normal = in.normal;
	out.texcoord = in.texcoord;
	out.color = uniforms.color;
	
	out.weight = in.weight;
	out.joint = vec4f(f32(in.joint[0]), f32(in.joint[1]), f32(in.joint[2]), f32(in.joint[3]));
	
	return out;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4<f32> {
    let texColor = textureSample(texture, smplr, in.texcoord);
    return texColor * in.color;
}
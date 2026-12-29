#pragma once

// GL4ES reproduces the original game's display-referred 8-bit rendering.
// Keep the OpenXR swapchain tagged as sRGB, but leave those bytes alone
// during rasterization and blending. Apply the desktop ramp once at the end.
struct QuestDisplay {
    struct Pass {
        GLuint program=0;
        GLint curve=-1;
        DisplayRamp applied{};
    } passes[2];
    GLuint vao=0;
    bool restoreConversion=false;

    static GLuint compile(GLenum type,const char* source,bool stereo=false){
        GLuint shader=glCreateShader(type);
        if(!shader)return 0;
        const char* parts[]={"#version 300 es\n",stereo?
            "#extension GL_OVR_multiview2 : require\nlayout(num_views=2) in;\n":"",source};
        glShaderSource(shader,3,parts,nullptr);
        glCompileShader(shader);
        GLint ok=0;
        glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(ok)return shader;
        char log[512]={};
        glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
        LOG("Display shader failed %s",log);
        glDeleteShader(shader);
        return 0;
    }
    static Pass link(bool stereo){
        const char* vertex=R"(
void main(){
    vec2 corner = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(2.0*corner-1.0, 0.0, 1.0);
}
)";
        const char* fragment=R"(
#extension GL_EXT_shader_framebuffer_fetch : require
precision highp float;
layout(location=0) inout vec4 pixel;
uniform vec3 curve;
void main(){
    pixel.rgb = clamp(curve.x * pow(pixel.rgb, vec3(curve.z)) + curve.y, 0.0, 1.0);
}
)";
        GLuint vs=compile(GL_VERTEX_SHADER,vertex,stereo);
        if(!vs)return {};
        GLuint fs=compile(GL_FRAGMENT_SHADER,fragment);
        GLuint program=fs?glCreateProgram():0;
        if(program){
            glAttachShader(program,vs);
            glAttachShader(program,fs);
            glLinkProgram(program);
        }
        glDeleteShader(vs);
        if(fs)glDeleteShader(fs);
        if(!program)return {};
        GLint ok=0;
        glGetProgramiv(program,GL_LINK_STATUS,&ok);
        GLint curve=ok?glGetUniformLocation(program,"curve"):-1;
        if(curve>=0)return {program,curve,{}};
        char log[512]={};
        glGetProgramInfoLog(program,sizeof(log),nullptr,log);
        LOG("Display link failed stereo=%d %s",stereo,log);
        glDeleteProgram(program);
        return {};
    }
    void open(bool stereo){
        GLint count=0;
        glGetIntegerv(GL_NUM_EXTENSIONS,&count);
        bool writeControl=false,fetch=false;
        for(int i=0;i<count;++i){
            auto name=reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,i));
            if(!name)continue;
            if(!strcmp(name,"GL_EXT_sRGB_write_control"))writeControl=true;
            if(!strcmp(name,"GL_EXT_shader_framebuffer_fetch"))fetch=true;
        }
        if(writeControl){
            restoreConversion=glIsEnabled(GL_FRAMEBUFFER_SRGB_EXT);
            if(restoreConversion)glDisable(GL_FRAMEBUFFER_SRGB_EXT);
            if(fetch){
                glGenVertexArrays(1,&vao);
                passes[0]=link(false);
                if(stereo)passes[1]=link(true);
            }
        }
        LOG("Display sRGB passthrough=%d ramp mono=%d stereo=%d",writeControl,
            passes[0].program!=0,passes[1].program!=0);
    }
    void close(){
        for(auto& pass:passes)if(pass.program)glDeleteProgram(pass.program);
        if(vao)glDeleteVertexArrays(1,&vao);
        if(restoreConversion)glEnable(GL_FRAMEBUFFER_SRGB_EXT);
        *this=QuestDisplay{};
    }
    void apply(bool stereo,int width,int height,const DisplayRamp& ramp){
        auto& pass=passes[stereo];
        if(!pass.program || !vao || ramp.identity())return;
        // The framebuffer-fetch pass reads each destination on the GPU. No
        // second texture, scene copy, or CPU pixel readback is needed. GL4ES
        // caches real GLES state, so put back every binding and enable we touch.
        GLint program=0,vertices=0,viewport[4];
        GLboolean mask[4];
        glGetIntegerv(GL_CURRENT_PROGRAM,&program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vertices);
        glGetIntegerv(GL_VIEWPORT,viewport);
        glGetBooleanv(GL_COLOR_WRITEMASK,mask);
        const GLenum caps[]={GL_BLEND,GL_CULL_FACE,GL_DEPTH_TEST,GL_STENCIL_TEST,GL_SCISSOR_TEST,GL_DITHER};
        GLenum disabled[sizeof(caps)/sizeof(*caps)];
        int count=0;
        for(GLenum cap:caps)if(glIsEnabled(cap)){
            glDisable(cap);
            disabled[count++]=cap;
        }
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glViewport(0,0,width,height);
        glUseProgram(pass.program);
        glBindVertexArray(vao);
        const auto& a=pass.applied;
        if(a.gain!=ramp.gain || a.bias!=ramp.bias || a.exponent!=ramp.exponent){
            glUniform3f(pass.curve,ramp.gain,ramp.bias,ramp.exponent);
            pass.applied=ramp;
        }
        glDrawArrays(GL_TRIANGLES,0,3);
        glBindVertexArray(vertices);
        glUseProgram(program);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        glColorMask(mask[0],mask[1],mask[2],mask[3]);
        while(count)glEnable(disabled[--count]);
    }
};

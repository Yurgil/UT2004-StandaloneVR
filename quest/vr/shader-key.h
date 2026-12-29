// Included in GL4ES fpe.c. Normalize only the FPE cache key. The live GL
// state remains intact, including the arguments of disabled texture stages.
static inline void utShaderKey(fpe_state_t* s){
    if(s->vertex_prg_enable || s->fragment_prg_enable)return;
    if(s->utVariableLight){
        // The dynamic program reads these per-light choices from uniforms.
        // Leave the original material and view count in the key.
        s->light_direction=0;
        s->light_cutoff180=0;
    }

    // Only layered fixed-function programs can read utScene. Keep sparse
    // masks and special fog modes separate. The live state supplies the
    // actual mask (1, 3, 7 or 15 for a shared set) and fog enable flag.
    if(s->utLayered){
        if(s->utVariableLight && s->light && s->light<=15 && !(s->light&(s->light+1))){
            s->utLightSet=1;
            s->light=15;
        }
        if(!s->fog || (s->fogmode==FPE_FOG_LINEAR && s->fogsource==FPE_FOG_SRC_DEPTH &&
                      s->fogdist==FPE_FOG_DIST_PLANE_ABS)){
            s->utDepthFog=1;
            s->fog=1;
            s->fogmode=FPE_FOG_LINEAR;
            s->fogsource=FPE_FOG_SRC_DEPTH;
            s->fogdist=FPE_FOG_DIST_PLANE_ABS;
        }
    }
    for(int i=0;i<MAX_TEX;++i){
        fpe_texenv_t* t=&s->texenv[i];
        if(!s->texture[i].textype){
            t->texenv=0;
            continue;
        }
        if(t->texenv!=FPE_COMBINE)continue;
        // In GL_COMBINE the generator takes channels from the operands.
        // Only the legacy texture-environment modes branch on the format.
        s->texture[i].texformat=0;
        int rgb=s->texcombine[i]&15,alpha=s->texcombine[i]>>4;
        t->texsrcrgb3=t->texoprgb3=t->texsrcalpha3=t->texopalpha3=0;
        if(rgb==FPE_CR_REPLACE)t->texsrcrgb1=t->texoprgb1=0;
        if(rgb!=FPE_CR_INTERPOLATE && rgb<FPE_CR_MOD_ADD)t->texsrcrgb2=t->texoprgb2=0;
        if(alpha==FPE_CR_REPLACE)t->texsrcalpha1=t->texopalpha1=0;
        if(alpha!=FPE_CR_INTERPOLATE && alpha<FPE_CR_MOD_ADD)t->texsrcalpha2=t->texopalpha2=0;
    }
}

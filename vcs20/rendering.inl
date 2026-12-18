// Apply debug rendering to depth-tested world geometry. HUD sprites and
// post-processing quads must keep their original render state.
using IndexedFn=HRESULT (WINAPI*)(Device*,D3DPRIMITIVETYPE,INT,UINT,UINT,UINT,UINT);
using PrimitiveFn=HRESULT (WINAPI*)(Device*,D3DPRIMITIVETYPE,UINT,UINT);
IndexedFn indexed;
PrimitiveFn primitive;
template<class F> HRESULT drawScene(Device* d,F draw){
    if(d!=device || (!wireframe() && !noFog()))return draw();
    DWORD z=0,fill=0,fog=0;
    if(FAILED(d->GetRenderState(D3DRS_ZENABLE,&z)) || !z)return draw();
    bool wire=wireframe() && SUCCEEDED(d->GetRenderState(D3DRS_FILLMODE,&fill));
    bool disable=noFog() && SUCCEEDED(d->GetRenderState(D3DRS_FOGENABLE,&fog)) && fog;
    if(wire)d->SetRenderState(D3DRS_FILLMODE,D3DFILL_WIREFRAME);
    if(disable)d->SetRenderState(D3DRS_FOGENABLE,FALSE);
    HRESULT result=draw();
    if(disable)d->SetRenderState(D3DRS_FOGENABLE,fog);
    if(wire)d->SetRenderState(D3DRS_FILLMODE,fill);
    return result;
}
HRESULT WINAPI onIndexed(Device* d,D3DPRIMITIVETYPE t,INT a,UINT b,UINT c,UINT e,UINT n){
    return drawScene(d,[&](){return indexed(d,t,a,b,c,e,n);});
}
HRESULT WINAPI onPrimitive(Device* d,D3DPRIMITIVETYPE t,UINT a,UINT n){
    return drawScene(d,[&](){return primitive(d,t,a,n);});
}
void meshLine(float* a,float* b){
    float x=(1+a[0])*width/2,y=(1-a[1])*height/2;
    float u=(1+b[0])*width/2,v=(1-b[1])*height/2;
    float len=hypotf(u-x,v-y);
    if(len<1)return;
    float nx=(y-v)/len*fontscale*0.5f,ny=(u-x)/len*fontscale*0.5f;
    auto pt=[](float x,float y){return Vertex{x,y,0,1,0xffffffff,50.5f/512,256.5f/512};};
    auto p=pt(x+nx,y+ny),q=pt(u+nx,v+ny),r=pt(u-nx,v-ny),s=pt(x-nx,y-ny);
    vertices.insert(vertices.end(),{p,q,r,p,r,s});
}

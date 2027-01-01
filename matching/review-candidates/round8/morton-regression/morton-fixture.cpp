static constexpr unsigned depth=8;
static constexpr unsigned width=1u<<depth;
static constexpr unsigned numCells=width*width;
static CellIndex ordinal(unsigned x,unsigned y){
    CellIndex value=0,place=1;
    while(x||y){value+=place*(x%2+2*(y%2));place*=4;x/=2;y/=2;}
    return value;
}
static unsigned referenceChecks=0,prefixChecks=0,childChecks=0,rectangleChecks=0;
static void enclosingSquare(unsigned l,unsigned t,unsigned r,unsigned b){
    assert(l<=r&&t<=b&&r<width&&b<width);
    unsigned expectedSide=1;
    while(l/expectedSide!=r/expectedSide||t/expectedSide!=b/expectedSide)expectedSide*=2;
    CellIndex p=mortonIndex(l,t),q=mortonIndex(r,b);
    unsigned actualSide=1;
    while(p!=q){p/=4;q/=4;actualSide*=2;}
    assert(actualSide==expectedSide);
    assert(p==ordinal(l/expectedSide,t/expectedSide));
    ++rectangleChecks;
}
int main(){
    std::array<unsigned char,numCells> seen{};
    for(unsigned y=0;y<width;++y)for(unsigned x=0;x<width;++x){
        const CellIndex got=mortonIndex(x,y);
        assert(got==ordinal(x,y));
        assert(got<numCells&&seen[got]==0);seen[got]=1;++referenceChecks;
        for(unsigned parentDepth=0;parentDepth<=depth;++parentDepth){
            const unsigned scale=1u<<(depth-parentDepth);
            const CellIndex descendants=CellIndex(scale)*scale;
            assert(got/descendants==mortonIndex(x/scale,y/scale));++prefixChecks;
        }
    }
    for(auto n:seen)assert(n==1);
    for(unsigned d=0;d<depth;++d){
        const unsigned dimension=1u<<d;
        for(unsigned y=0;y<dimension;++y)for(unsigned x=0;x<dimension;++x){
            const CellIndex base=mortonIndex(x,y)*4;
            for(unsigned uy=0;uy<2;++uy)for(unsigned ux=0;ux<2;++ux){
                assert(mortonIndex(2*x+ux,2*y+uy)==base+ux+2*uy);++childChecks;
            }
        }
    }
    const unsigned spans[]={1,3,7,15,31};
    for(unsigned l=0;l<width;l+=17)for(unsigned t=0;t<width;t+=19)
        for(unsigned w:spans)for(unsigned h:spans)
            if(l+w<=width&&t+h<=width)enclosingSquare(l,t,l+w-1,t+h-1);
    enclosingSquare(0,0,width-1,width-1);
    enclosingSquare(127,127,128,128);
    enclosingSquare(0,0,127,127);
    enclosingSquare(128,128,255,255);
    assert(referenceChecks==65536&&prefixChecks==589824&&childChecks==87380);
    assert(rectangleChecks==5029);
    std::printf("ranks=%u permutation=%u ancestor-prefix=%u child-order=%u rectangles=%u\n",referenceChecks,numCells,prefixChecks,childChecks,rectangleChecks);
}

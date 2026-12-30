package dev.samsara.menu;
public final class ViewportCheck {
    static int checks;
    static void check(boolean value){if(!value)throw new AssertionError("viewport check "+checks);checks++;}
    public static void main(String[] args){
        for(int[] dims:new int[][]{{3200,1440,1600,1200},{2400,1080,1920,1080},{1600,1200,1600,1200},{1080,2400,2400,1080},{1000,750,2000,1500},{3392,2400,1696,1200}}){
            ViewportGeometry geometry=new ViewportGeometry(dims[0],dims[1],3);
            check(geometry.valid());
            for(float normalized:new float[]{0,.1f,.5f,.9f,1}){
                float x=dims[0]*normalized,y=dims[1]*(1-normalized);
                float bufferX=x*geometry.bufferScaleX(dims[2]),bufferY=y*geometry.bufferScaleY(dims[3]);
                check(Math.abs(bufferX-geometry.width*normalized*geometry.bufferScaleX(dims[2]))<.01f);
                check(Math.abs(bufferX/geometry.bufferScaleX(dims[2])-x)<.01f&&Math.abs(bufferY/geometry.bufferScaleY(dims[3])-y)<.01f);
            }
            check(geometry.sameSize(new ViewportGeometry(dims[0],dims[1],3)));
            check(!geometry.sameSize(new ViewportGeometry(dims[0],dims[1],2)));
            check(!geometry.sameSize(new ViewportGeometry(dims[1],dims[0],3)));
        }
        ViewportGeometry full=new ViewportGeometry(3200,1440,3),small=new ViewportGeometry(1000,750,2);
        check(!full.sameSize(small));check(full.width==3200&&full.height==1440);
        check(!new ViewportGeometry(0,0,Float.NaN).valid());check(new ViewportGeometry(0,0,Float.NaN).density==1);
        System.out.println("PASS "+checks+" view/buffer geometry checks; no device access");
    }
}

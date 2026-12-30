package dev.samsara.menu;

final class ViewportGeometry {
    final int width,height;
    final float density;
    ViewportGeometry(int width,int height,float density){this.width=Math.max(0,width);this.height=Math.max(0,height);this.density=Float.isFinite(density)&&density>0?density:1;}
    boolean valid(){return width>1&&height>1;}
    boolean sameSize(ViewportGeometry other){return other!=null&&width==other.width&&height==other.height&&density==other.density;}
    float bufferScaleX(int width){return valid()&&width>1?(float)width/this.width:1;}
    float bufferScaleY(int height){return valid()&&height>1?(float)height/this.height:1;}
}

/* Coastal sunset header, drawn at triple density along with the type. */
static void polyInk(HDC dc,POINT *pt,int n,COLORREF color){
 HBRUSH b=CreateSolidBrush(color);HGDIOBJ last=SelectObject(dc,b),pen=SelectObject(dc,GetStockObject(NULL_PEN));
 Polygon(dc,pt,n);SelectObject(dc,pen);SelectObject(dc,last);DeleteObject(b);
}
static void palm(HDC dc,int x,int y,float scale){
 COLORREF shade=RGB(20,17,60);
 POINT trunk[]={{x,y},{x+3,y},{x+14*scale,y+32*scale},{x+26*scale,y+94*scale},{x+14*scale,y+94*scale},{x+9*scale,y+35*scale}};
 polyInk(dc,trunk,6,shade);
 for(int i=0;i<9;i++){
   float t=i*.61f-4.1f,dx=cosf(t)*(i%2?53:43)*scale,dy=sinf(t)*30*scale;
   for(int j=0;j<12;j++){
    float u=j/12.f,v=(j+1)/12.f;
    float ax=x+u*dx,ay=y+dy*u-12*scale*sinf(u*3.14f);
    float bx=x+v*dx,by=y+dy*v-12*scale*sinf(v*3.14f);
    float frond=(2+9*sinf(v*3.14f))*scale;
    POINT leaf[]={{ax,ay},{bx,by},{bx+dx*.06f,by+frond},{ax,ay+2}};
    polyInk(dc,leaf,4,shade);
   }
 }
}

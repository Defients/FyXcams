#pragma once
#include <objidl.h>
#include <gdiplus.h>
#include <shlwapi.h>
#pragma comment(lib,"shlwapi.lib")
#pragma comment(lib,"gdiplus.lib")

namespace fyxcam::controller::inten {
inline Gdiplus::Bitmap* embedded_wordmark=nullptr;
struct Artwork {
    ULONG_PTR token{};
    IStream* wordmark_stream=nullptr;
    Gdiplus::Bitmap* wordmark_bitmap=nullptr;
    Artwork() {
        BufferedPaintInit();
        Gdiplus::GdiplusStartupInput input;
        if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) return;
        auto module=GetModuleHandleW(nullptr);
        auto resource=FindResourceW(module,MAKEINTRESOURCEW(102),RT_RCDATA);
        if(!resource) return;
        auto loaded=LoadResource(module,resource);
        if(!loaded) return;
        auto bytes=static_cast<const BYTE*>(LockResource(loaded));
        auto size=SizeofResource(module,resource);
        if(!bytes || !size) return;
        wordmark_stream=SHCreateMemStream(bytes,size);
        if(!wordmark_stream) return;
        // GDI+ requires the source stream to outlive the decoded image.
        wordmark_bitmap=Gdiplus::Bitmap::FromStream(wordmark_stream);
        if(wordmark_bitmap && wordmark_bitmap->GetLastStatus()==Gdiplus::Ok &&
           wordmark_bitmap->GetWidth()==2170 && wordmark_bitmap->GetHeight()==725)
            embedded_wordmark=wordmark_bitmap;
    }
    ~Artwork() {
        embedded_wordmark=nullptr;
        delete wordmark_bitmap;
        if(wordmark_stream) wordmark_stream->Release();
        if(token) Gdiplus::GdiplusShutdown(token);
        BufferedPaintUnInit();
    }
};

inline void wordmark(HDC dc,RECT area,float progress) {
    using namespace Gdiplus;
    // Native contours retain a sharp fallback and constrain the focus sheen.
    // The embedded metallic website artwork is the normal rendering path.
    // Keep the facets sharp at small sizes without resampling the PNG margins.
    GraphicsPath lettering, monogram, cuts;
    auto contour=[](GraphicsPath& path,std::initializer_list<Point> points) {
        path.AddPolygon(points.begin(),int(points.size()));
    };
    contour(lettering,{{76,518},{125,454},{149,332},{204,274},{154,306},{178,189},{138,141},
        {432,141},{397,250},{363,190},{288,187},{265,292},{326,292},{370,254},{344,394},
        {311,343},{253,342},{227,465},{270,511}});
    contour(lettering,{{388,261},{505,225},{466,411},{476,429},{494,429},{525,413},{560,287},
        {532,247},{679,238},{642,286},{594,478},{506,598},{393,644},{334,595},{380,519},
        {414,565},{457,564},{484,530},{513,456},{420,507},{372,452},{409,294}});
    contour(monogram,{{613,140},{820,140},{790,177},{829,256},{906,169},{895,141},{1044,133},
        {864,324},{948,484},{980,517},{767,517},{812,465},{775,385},{712,469},{728,510},
        {581,522},{750,324},{679,194}});
    contour(cuts,{{840,284},{1002,173},{939,242}});
    contour(cuts,{{820,325},{653,451},{699,400}});
    contour(lettering,{{1213,275},{1158,349},{1138,271},{1092,273},{1058,301},{1041,420},
        {1064,458},{1084,456},{1163,404},{1156,456},{1096,513},{1001,515},{944,455},
        {990,283},{1080,225},{1172,225}});
    contour(lettering,{{1231,274},{1294,227},{1391,227},{1431,274},{1396,464},{1428,470},
        {1402,499},{1299,523},{1306,474},{1257,511},{1190,515},{1162,453},{1203,372},
        {1330,326},{1337,284},{1327,267},{1301,265},{1242,326}});
    contour(lettering,{{1323,364},{1278,386},{1255,420},{1257,440},{1269,453},{1284,453},{1308,436}});
    contour(lettering,{{1453,250},{1579,208},{1567,270},{1622,227},{1666,225},{1706,267},
        {1767,226},{1808,225},{1854,265},{1817,473},{1837,507},{1707,515},{1735,469},
        {1765,309},{1756,292},{1740,293},{1700,326},{1667,472},{1687,500},{1558,515},
        {1587,468},{1610,309},{1599,292},{1581,293},{1555,310},{1525,470},{1545,505},
        {1403,519},{1442,469},{1479,280}});
    contour(lettering,{{2096,266},{2052,328},{2023,266},{1989,266},{1968,283},{1964,301},
        {2075,389},{2046,460},{1969,519},{1864,518},{1832,465},{1878,394},{1910,469},
        {1943,472},{1961,466},{1974,439},{1864,346},{1887,275},{1959,224},{2055,224}});
    RectF box;
    lettering.GetBounds(&box);
    Matrix fit;
    fit.Translate(float(area.left),float(area.top));
    fit.Scale((area.right-area.left)/box.Width,(area.bottom-area.top)/box.Height);
    fit.Translate(-box.X,-box.Y);
    lettering.Transform(&fit);
    monogram.Transform(&fit);
    cuts.Transform(&fit);
    lettering.AddPath(&monogram,FALSE);
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    SolidBrush shadow(Color(150,28,0,8));
    g.TranslateTransform(0,2);
    g.FillPath(&shadow,&lettering);
    g.ResetTransform();
    LinearGradientBrush foil(Point(area.left,area.top-1),Point(area.left,area.bottom+1),
                             Color(255,253,229),Color(176,126,68));
    Color colors[]={Color(255,244,216),Color(255,251,232),Color(230,192,134),Color(255,233,188),Color(201,148,91)};
    REAL stops[]={0,.34f,.61f,.74f,1};
    foil.SetInterpolationColors(colors,stops,5);
    if(embedded_wordmark) {
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        // Crop only the transparent artwork margins, not the lettering.
        g.DrawImage(embedded_wordmark,Rect(area.left,area.top,area.right-area.left,area.bottom-area.top),
                    75,132,2022,513,UnitPixel);
    } else {
        g.FillPath(&foil,&lettering);
        LinearGradientBrush gold(Point(area.left,area.top-1),Point(area.left,area.bottom+1),
                                 Color(255,217,126),Color(207,135,55));
        g.FillPath(&gold,&monogram);
        SolidBrush facets(Color(255,234,182));
        g.FillPath(&facets,&cuts);
    }
    if (progress>0 && progress<1) {
        const float width=float(area.right-area.left);
        const float x=area.left+width*(1.6f*progress-.3f);
        LinearGradientBrush glint(PointF(x-width*.18f,float(area.top)),PointF(x+width*.18f,area.top+width*.12f),
                                  Color(0,255,255,255),Color(0,255,255,255));
        Color gleam[]={Color(0,255,255,255),Color(156,255,255,245),Color(0,255,255,255)};
        REAL positions[]={0,.5f,1};
        glint.SetInterpolationColors(gleam,positions,3);
        g.SetClip(RectF(x-.28f*width,float(area.top),.52f*width,float(area.bottom-area.top)));
        g.FillPath(&glint,&lettering);
    }
}

// Engraved focus scale around the original optical mark, only while idle.
inline void dial(HDC dc,int x,int y,UINT dpi) {
    using namespace Gdiplus;
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(float(x),float(y));
    g.ScaleTransform(dpi/96.f,dpi/96.f);
    // The satin baffle disappears completely once video is present.
    GraphicsPath circle;
    circle.AddEllipse(-145,-145,290,290);
    PathGradientBrush vignette(&circle);
    vignette.SetCenterColor(Color(42,37,37));
    Color outer(10,10,13);
    int count=1;
    vignette.SetSurroundColors(&outer,&count);
    g.FillPath(&vignette,&circle);
    Pen thread(Color(42,40,41));
    for (int radius : {59,63,66,69})
        g.DrawEllipse(&thread,-radius,-radius,2*radius,2*radius);
    Pen rim(Color(60,54,51)), tick(Color(119,98,73)),hair(Color(69,62,54));
    SolidBrush well(Color(7,7,10));
    g.FillEllipse(&well,-41,-41,82,82);
    g.DrawEllipse(&rim,-42,-42,84,84);
    g.DrawEllipse(&rim,-54,-54,108,108);
    for(int i=0;i<72;i++){
        g.DrawLine(i%6?&hair:&tick,0,-51,0,i%6?-49:-45);
        g.RotateTransform(5);
    }
}
} // namespace fyxcam::controller::inten

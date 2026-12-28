#ifndef CTRL_FFDPARAM
#define CTRL_FFDPARAM

namespace ctrl {

class FFDParam {
public:
    enum Type { Type_Drag, Type_Pencil, Type_Eraser, Type_Select, Type_TERM };
    enum MaskTool { MaskTool_Freehand, MaskTool_Polygon, MaskTool_TERM };
    enum MaskOperation { MaskOperation_Add, MaskOperation_Subtract, MaskOperation_TERM };

    FFDParam():
        type(Type_Pencil),
        maskTool(MaskTool_Freehand),
        maskOperation(MaskOperation_Add),
        maskClearRequest(0),
        maskProtectOutside(false),
        freeTransformStartRequest(0),
        freeTransformAcceptRequest(0),
        freeTransformCancelRequest(0),
        hardness(1),
        radius(100),
        pressure(0.5f),
        blur(0.0f),
        radiusAmount(10),
        eraseHardness(1),
        eraseRadius(100),
        erasePressure(0.1f),
        focusRadius(1.0f),
        softSelection(false),
        softRadius(100),
        softHardness(0),
        hullVertices(false) {}
    Type type;
    MaskTool maskTool;
    MaskOperation maskOperation;
    unsigned int maskClearRequest;
    bool maskProtectOutside;
    unsigned int freeTransformStartRequest;
    unsigned int freeTransformAcceptRequest;
    unsigned int freeTransformCancelRequest;

    // deformer
    int hardness; // 0, 1, 2
    int radius; // 5~1000
    float pressure; // 0.0~1.0
    float blur; // 0.0~1.0
    int radiusAmount; // 1~100, shared between deformer and eraser

    // eraser
    int eraseHardness; // 0, 1, 2
    int eraseRadius; // 5~1000
    float erasePressure;

    // focuser
    float focusRadius;

    // soft selection for vertex dragging
    bool softSelection;
    int softRadius;
    int softHardness;
    bool hullVertices;
};

} // namespace ctrl

#endif // CTRL_FFDPARAM

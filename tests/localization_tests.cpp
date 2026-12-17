#include <gyrolib/gyrolib.h>
#include <cstring>
#include <cstdio>

int main() {
    gl_context* context=gl_create(GL_ABI_VERSION);
    if(!context)return 1;
    bool ok=std::strcmp(gl_text(nullptr,"GyroEnabled"),"GYROSCOPE")==0;
    // Cover the first/last language, mixed-case keys, punctuation, UTF-8,
    // absent keys and null input. Sorting must be ordinal on every build host.
    struct Translation {const char *language,*key,*expected;};
    const Translation cases[]={
        {"en","SensitivityX","SENSITIVITY X"},
        {"fr","SensitivityX","SENSIBILITÉ X"},
        {"de","GyroEnabled","GYROSKOP"},
        {"pt","GyroEnabled","GIROSCÓPIO"},
        {"pt","InvertYaw","INVERTER GUINADA"},
        {"de","InvertRoll","ROLLEN INVERTIEREN"},
        {"es","GyroEnabled","GIROSCOPIO"},
        {"it","GyroEnabled","GIROSCOPIO"},
        {"ru","GyroEnabled","ГИРОСКОП"},
        {"zh-CN","GyroEnabled","陀螺仪"},
        {"zh-CN","warning.double","请在 Steam 中关闭陀螺仪转鼠标和陀螺仪转摇杆，以免视角重复移动。"},
        {"en","does.not.exist","?"},
        {"fr","","?"},
        {"en",nullptr,"?"}
    };
    const Translation catalog[]={
#include "localization_catalog.inc"
    };
    for(const auto& test:catalog){
        if(gl_set_language(context,test.language)!=GL_OK||std::strcmp(gl_text(context,test.key),test.expected)!=0){
            std::fprintf(stderr,"Catalog mismatch: %s/%s\n",test.language,test.key);ok=false;
        }
    }
    for(const auto& test:cases){
        if(gl_set_language(context,test.language)!=GL_OK ||
           std::strcmp(gl_text(context,test.key),test.expected)!=0){
            std::fprintf(stderr,"Translation failed: %s/%s\n",test.language,test.key?test.key:"(null)");
            ok=false;
        }
    }
    // A text override changes the texts, never the selected language.
    const auto text=[&](const char* expected){return std::strcmp(gl_text(context,"GyroEnabled"),expected)==0;};
    ok&=!gl_get_text_language(nullptr)&&!gl_get_text_language(context);
    ok&=gl_set_language(context,"ru")==GL_OK&&gl_set_text_language(context,"en")==GL_OK&&text("GYROSCOPE")&&
        std::strcmp(gl_get_text_language(context),"en")==0&&
        std::strcmp(gl_get_language(context),"ru")==0&&gl_set_text_language(context,"xx")==GL_INVALID&&text("GYROSCOPE")&&
        gl_set_language(context,"de")==GL_OK&&text("GYROSCOPE")&&gl_set_text_language(context,nullptr)==GL_OK&&text("GYROSKOP")&&
        !gl_get_text_language(context);
    gl_destroy(context);
    return ok?0:1;
}

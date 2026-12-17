#pragma once
#include "host.hpp"
#include "inheritance_widgets.hpp"
#include <imgui.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace tps {
// Example host-owned frontend. Only the public C menu model is used here:
// no gl_panel_draw, private GyroLib headers, copied settings or INI parser.
struct PauseMenu {
    uint64_t tab_id{};
    bool opened{},select_tab=true;
    int32_t result=GL_OK;

    struct Language {
        const char* code;
        const char* name;
        ImWchar probe;
        bool drawable() const {return ImGui::GetFont()->IsGlyphInFont(probe);}
    };
    static constexpr Language languages[]={
        {"en","English",'E'},{"fr","Français",u'é'},{"de","Deutsch",u'ü'},{"es","Español",u'ñ'},
        {"it","Italiano",u'à'},{"pt","Português",u'ê'},{"ru","Русский",u'Р'},{"zh-CN","简体中文",u'中'}
    };
    static const Language* drawable_language(const char* code){
        for(const auto& lang:languages)
            if(!std::strcmp(code,lang.code)&&lang.drawable())return &lang;
        return nullptr;
    }
    // The host and F10 can have different fonts. Keep the fallback local to Pause.
    struct MenuText {
        gl_context* restore{};
        std::string previous;
        explicit MenuText(gl_context* c){
            const char* current=gl_get_text_language(c);
            if(drawable_language(current?current:gl_get_language(c)))return;
            if(current)previous=current;
            if(gl_set_text_language(c,"en")==GL_OK)restore=c;
        }
        ~MenuText(){if(restore)gl_set_text_language(restore,previous.empty()?nullptr:previous.c_str());}
        MenuText(const MenuText&)=delete;
        MenuText& operator=(const MenuText&)=delete;
    };
    static void help(const char* description){
        if(!description||!*description||(!ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)&&!ImGui::IsItemFocused()))return;
        const float wrap=std::min(28*ImGui::GetFontSize(),ImGui::GetIO().DisplaySize.x-64);
        ImGui::BeginTooltip();ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+wrap);
        ImGui::TextUnformatted(description);ImGui::PopTextWrapPos();ImGui::EndTooltip();
    }
    static const char* suffix(const char* id){
        if(std::strncmp(id,"context.",8))return id;
        const auto* p=std::strchr(id+8,'.');return p?p+1:id;
    }
    static uint32_t control_group(const char* key,double value){
        if(!std::strcmp(key,"gyro.activation")&&int(value)==GL_HOLD_DISABLE)return GL_ADVANCED_HOLD_DISABLE;
        if(!std::strcmp(key,"gyro.smoothing_ms"))return GL_ADVANCED_SMOOTHING;
        if(!std::strcmp(key,"gyro.acceleration")&&value>0)return GL_ADVANCED_ACCELERATION;
        if(!std::strcmp(key,"flick.mode")&&int(value)!=GL_FLICK_OFF)return GL_ADVANCED_FLICK;
        if(!std::strcmp(key,"camera.recenter_button")&&value>0)return GL_ADVANCED_RECENTER;
        return GL_ADVANCED_NONE;
    }
    void marker(gl_context* c,const gl_setting_info& s){gyro_profile_widgets::marker(c,s.id,[&](const char* id){result=gl_setting_inherit(c,id);});}
    void widget(gl_context* c,const gl_setting_info& s,float width){
        const float mark=gyro_profile_widgets::marker_width(c,s.id);
        width=width<0?width-mark:width>0?std::max(40.f,width-mark):width;
        ImGui::PushID(s.id);ImGui::BeginDisabled(!s.available);ImGui::SetNextItemWidth(width);
        if(s.type==GL_SETTING_BOOL){
            bool value=s.value!=0;if(ImGui::Checkbox("##value",&value))result=gl_setting_set(c,s.id,value);
        }else if(s.type==GL_SETTING_NUMBER){
            const int count=int(std::round((s.maximum-s.minimum)/s.step));
            int tick=int(std::round((s.value-s.minimum)/s.step));
            char format[80];const auto* unit=std::strcmp(s.unit,"%")==0?"%%":s.unit;
            std::snprintf(format,sizeof(format),s.step>=1?"%.0f %s":"%.2f %s",s.value,unit);
            if(s.value==0&&std::strcmp(suffix(s.id),"gyro.smoothing_ms")==0)std::snprintf(format,sizeof(format),"%s",gl_text(c,"off"));
            if(ImGui::SliderInt("##value",&tick,0,count,format))result=gl_setting_set(c,s.id,s.minimum+tick*s.step);
        }else if(s.type==GL_SETTING_ENUM){
            const char* preview=gl_text(c,"unavailable");
            for(uint32_t n=0;n<gl_menu_choice_count(c,s.id);++n){gl_choice choice{};
                if(gl_choice_at(c,s.id,n,&choice)==GL_OK&&choice.value==s.value)preview=choice.label;}
            if(ImGui::BeginCombo("##value",preview)){
                for(uint32_t n=0;n<gl_menu_choice_count(c,s.id);++n){gl_choice choice{};
                    if(gl_choice_at(c,s.id,n,&choice)!=GL_OK||!choice.available)continue;
                    ImGui::PushID(int(n));
                    if(ImGui::Selectable(choice.label,choice.value==s.value))result=gl_setting_set(c,s.id,choice.value);
                    if(choice.value==s.value)ImGui::SetItemDefaultFocus();
                    help(gl_choice_description(c,s.id,choice.value));ImGui::PopID();
                }
                ImGui::EndCombo();
            }
        }else if(s.type==GL_SETTING_ACTION){if(ImGui::Button(s.label,ImVec2(width,0)))result=gl_action(c,s.id);}
        help(s.description);marker(c,s);ImGui::EndDisabled();ImGui::PopID();
    }
    void controllers(gl_context* c){
        std::vector<gl_endpoint> devices,sensors;
        for(uint32_t i=0;i<gl_endpoint_count(c);++i){gl_endpoint e{};
            if(gl_get_endpoint(c,i,&e)!=GL_OK||!e.connected)continue;
            if(gl_is_motion_companion(c,e.id)){sensors.push_back(e);continue;}
            if(std::none_of(devices.begin(),devices.end(),[&](auto& d){return d.physical_id==e.physical_id;}))devices.push_back(e);
        }
        const auto selected=gl_get_selected_device(c);
        const char* preview=gl_text(c,!devices.empty()&&selected?"ui.controller.disconnected":"ui.controller.none");
        for(const auto& d:devices)if(d.physical_id==selected)preview=d.name;
        ImGui::BeginDisabled(devices.empty());
        ImGui::AlignTextToFramePadding();ImGui::TextUnformatted(gl_text(c,"ui.controller"));ImGui::SameLine();ImGui::SetNextItemWidth(-1);
        if(ImGui::BeginCombo("##controller",preview)){
            for(const auto& d:devices){ImGui::PushID(std::to_string(d.physical_id).c_str());
                if(ImGui::Selectable(d.name,d.physical_id==selected))result=gl_select_device(c,d.physical_id);ImGui::PopID();}
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if(!gyro_profile_widgets::controller_connected(c))return;
        help(gl_text(c,"warning.double"));
        if(gl_motion_sensor_needs_selection(c,selected)){
            const auto bound=gl_get_motion_sensor(c,selected);const char* sensor=gl_text(c,"ui.sensor.choose");
            for(const auto& e:sensors)if(e.id==bound)sensor=e.name;
            ImGui::AlignTextToFramePadding();ImGui::TextUnformatted(gl_text(c,"ui.sensor"));ImGui::SameLine();ImGui::SetNextItemWidth(-1);
            if(ImGui::BeginCombo("##sensor",sensor)){
                for(const auto& e:sensors){if(!gl_endpoint_motion_available(c,e.id))continue;ImGui::PushID(std::to_string(e.id).c_str());
                    if(ImGui::Selectable(e.name,e.id==bound))result=gl_bind_motion_sensor(c,selected,e.id);ImGui::PopID();}
                ImGui::EndCombo();
            }
            help(gl_text(c,"ui.sensor.help"));
        }
    }
    void rows(gl_context* c,uint64_t tab,float scale){
        // Re-query each frame: capabilities, calibration and edits from F10 may
        // have changed. Native engines can instead invalidate on gl_poll_event.
        gyro_profile_widgets::parent_selector(c,uint32_t(tab-1),[&](uint32_t view,uint32_t parent){result=gl_set_context_parent(c,view,parent);});
        const uint32_t count=gl_menu_tab_setting_count(c,tab);
        std::vector<gl_setting_info> rows;
        for(uint32_t i=0;i<count;++i){gl_setting_info s{};
            if(gl_menu_tab_setting_at(c,tab,i,&s)==GL_OK&&s.visible)rows.push_back(s);}
        const auto find=[&](const char* key)->const gl_setting_info*{
            for(const auto& s:rows)if(std::strcmp(suffix(s.id),key)==0)return &s;return nullptr;};
        if(ImGui::BeginTable("profile",2,ImGuiTableFlags_SizingStretchProp|ImGuiTableFlags_RowBg)){
            ImGui::TableSetupColumn("label",0,.43f);ImGui::TableSetupColumn("value",0,.57f);
            std::vector<ImVec2> child_labels,activator_labels;
            float label_bottom=0,parent_stem=0,activator_top=0,activator_stem=0;
            bool activator_heading=false;
            const auto draw_row=[&](const gl_setting_info& s,bool detail){
                const auto* key=suffix(s.id);auto group=control_group(key,s.value);
                if(group==GL_ADVANCED_RECENTER&&std::none_of(rows.begin(),rows.end(),[](const auto& row){return gl_setting_advanced_group(row.id)==GL_ADVANCED_RECENTER;}))group=GL_ADVANCED_NONE;
                if(!std::strcmp(key,"gyro.invert_x")||!std::strcmp(key,"gyro.invert_y")||!std::strcmp(key,"gyro.invert_roll")||!std::strcmp(key,"activation.block_long_press")||
                    !std::strcmp(key,"activation.stick_threshold")||!std::strcmp(key,"activation.trigger_threshold"))return;
                ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::AlignTextToFramePadding();
                const float start=ImGui::GetCursorPosX();
                const float button_width=ImGui::GetFrameHeight(),gutter=button_width+ImGui::GetStyle().ItemSpacing.x;
                float parent_bottom=0;
                parent_stem=ImGui::GetCursorScreenPos().x+button_width*.5f;
                if(group){
                    ImGui::PushID(s.id);const auto id=ImGui::GetID("advanced-open");
                    // First shown, Smoothing opens by itself with trigger damping on; the user's toggle wins afterwards.
                    const auto* damping=group==GL_ADVANCED_SMOOTHING?find("gyro.trigger_damping"):nullptr;
                    auto* storage=ImGui::GetStateStorage();const bool expanded=*storage->GetIntRef(id,damping&&damping->value!=0)!=0;
                    ImGui::BeginDisabled(!s.available);
                    if(ImGui::Button(expanded?"-###advanced-toggle":"+###advanced-toggle",ImVec2(button_width,0)))storage->SetBool(id,!expanded);
                    parent_bottom=ImGui::GetItemRectMax().y;
                    ImGui::EndDisabled();help(gl_text(c,group==GL_ADVANCED_SMOOTHING?"ui.advanced.smoothing":
                        group==GL_ADVANCED_ACCELERATION?"ui.advanced.acceleration":
                        group==GL_ADVANCED_RECENTER?"ui.advanced.recenter":
                        group==GL_ADVANCED_HOLD_DISABLE?"ui.advanced.hold_disable":"ui.advanced.flick"));ImGui::PopID();
                    ImGui::SameLine(start+gutter);
                }else ImGui::SetCursorPosX(start+gutter+(detail?16*scale:gl_setting_is_activator(s.id)?24*scale:0));
                ImGui::AlignTextToFramePadding();
                ImGui::BeginDisabled(!s.available);
                ImGui::PushTextWrapPos(0);ImGui::TextUnformatted(s.label);ImGui::PopTextWrapPos();help(s.description);
                ImGui::EndDisabled();
                const auto label_min=ImGui::GetItemRectMin(),label_max=ImGui::GetItemRectMax();label_bottom=std::max(label_max.y,parent_bottom);
                if(detail)child_labels.push_back(ImVec2(label_min.x,(label_min.y+label_max.y)*.5f));
                if(gl_setting_is_activator(s.id))activator_labels.push_back(ImVec2(label_min.x,(label_min.y+label_max.y)*.5f));
                ImGui::TableNextColumn();const auto width=ImGui::GetContentRegionAvail().x;
                const bool axis=!std::strcmp(key,"sensitivity_x")||!std::strcmp(key,"sensitivity_y");
                const auto* beside=axis?find(!std::strcmp(key,"sensitivity_x")?"gyro.invert_x":"gyro.invert_y"):
                    !std::strcmp(key,"activation.button")?find("activation.block_long_press"):nullptr;
                const auto* roll=!std::strcmp(key,"sensitivity_x")?find("gyro.invert_roll"):nullptr;
                const auto* limit=!std::strcmp(key,"activation.trigger")?find("activation.trigger_threshold"):
                    !std::strcmp(key,"activation.stick_deflection")?find("activation.stick_threshold"):nullptr;
                if(beside){
                    const auto* label=gl_text(c,axis?"ui.invert.short":"ui.block_long_press");
                    const auto checkbox_width=[&](const char* name){return ImGui::GetFrameHeight()+ImGui::CalcTextSize(name).x+ImGui::GetStyle().ItemInnerSpacing.x;};
                    const float gap=ImGui::GetStyle().ItemSpacing.x;
                    const float reserved=roll?ImGui::CalcTextSize(label).x+checkbox_width(gl_text(c,"ui.invert.yaw.short"))+
                        checkbox_width(gl_text(c,"ui.invert.roll.short"))+3*gap:checkbox_width(label)+gap;
                    const float extra=gyro_profile_widgets::marker_width(c,beside->id)+(roll?gyro_profile_widgets::marker_width(c,roll->id):0);
                    widget(c,s,std::max(40.f,width-reserved-extra));ImGui::SameLine();
                    const auto checkbox=[&](const gl_setting_info& setting,const char* name){
                        ImGui::PushID(setting.id);ImGui::BeginDisabled(!setting.available);bool inverted=setting.value!=0;
                        if(ImGui::Checkbox(name,&inverted))result=gl_setting_set(c,setting.id,inverted);
                        help(setting.description);marker(c,setting);ImGui::EndDisabled();ImGui::PopID();
                    };
                    if(roll){
                        ImGui::AlignTextToFramePadding();ImGui::TextDisabled("%s",label);ImGui::SameLine();
                        checkbox(*beside,gl_text(c,"ui.invert.yaw.short"));ImGui::SameLine();
                        checkbox(*roll,gl_text(c,"ui.invert.roll.short"));
                    }else checkbox(*beside,label);
                }else if(limit){
                    const auto* label=gl_text(c,"ui.threshold.short");
                    const float reserved=ImGui::CalcTextSize(label).x+110*scale+2*ImGui::GetStyle().ItemSpacing.x+gyro_profile_widgets::marker_width(c,limit->id);
                    widget(c,s,std::max(40.f,width-reserved));ImGui::SameLine();ImGui::AlignTextToFramePadding();
                    ImGui::TextDisabled("%s",label);help(limit->description);ImGui::SameLine();
                    ImGui::PushID(limit->id);ImGui::BeginDisabled(!limit->available);ImGui::SetNextItemWidth(110*scale);
                    int tick=int(std::round((limit->value-limit->minimum)/limit->step));
                    const int ticks=int(std::round((limit->maximum-limit->minimum)/limit->step));
                    char format[32];std::snprintf(format,sizeof(format),"%.2f",limit->value);
                    if(ImGui::SliderInt("##threshold",&tick,0,ticks,format))result=gl_setting_set(c,limit->id,limit->minimum+tick*limit->step);
                    help(limit->description);marker(c,*limit);ImGui::EndDisabled();ImGui::PopID();
                }else widget(c,s,-1);
            };
            for(const auto& s:rows){
                if(gl_setting_advanced_group(s.id)!=GL_ADVANCED_NONE)continue;
                if(gl_setting_is_activator(s.id)&&!activator_heading){
                    activator_heading=true;ImGui::TableNextRow();ImGui::TableSetColumnIndex(0);
                    const float gutter=ImGui::GetFrameHeight()+ImGui::GetStyle().ItemSpacing.x;
                    activator_stem=ImGui::GetCursorScreenPos().x+gutter+8*scale;
                    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+gutter);
                    ImGui::TextDisabled("%s",gl_text(c,"ui.activators"));activator_top=ImGui::GetItemRectMax().y+4*scale;
                }
                draw_row(s,false);
                const auto group=control_group(suffix(s.id),s.value);
                ImGui::PushID(s.id);const bool expanded=ImGui::GetStateStorage()->GetBool(ImGui::GetID("advanced-open"));ImGui::PopID();
                if(group&&expanded){
                    const float branch_top=label_bottom+4*scale,stem=parent_stem;child_labels.clear();
                    for(const auto& option:rows)if(gl_setting_advanced_group(option.id)==group)draw_row(option,true);
                    if(!child_labels.empty()){
                        ImGui::TableSetColumnIndex(0);
                        const float x=stem;auto* draw=ImGui::GetWindowDrawList();
                        const auto color=IM_COL32(80,159,167,220);
                        draw->AddLine(ImVec2(x,branch_top),ImVec2(x,child_labels.back().y),color,2*scale);
                        for(const auto& label:child_labels)draw->AddLine(ImVec2(x,label.y),ImVec2(label.x-6*scale,label.y),color,2*scale);
                    }
                }
            }
            if(!activator_labels.empty()){
                ImGui::TableSetColumnIndex(0);auto* draw=ImGui::GetWindowDrawList();const auto color=IM_COL32(80,159,167,220);
                draw->AddLine(ImVec2(activator_stem,activator_top),ImVec2(activator_stem,activator_labels.back().y),color,2*scale);
                for(const auto& label:activator_labels)draw->AddLine(ImVec2(activator_stem,label.y),ImVec2(label.x-6*scale,label.y),color,2*scale);
            }
            ImGui::EndTable();
        }
    }
    float calibration(gl_context* c,float scale,bool measure=false){
        gl_setting_info automatic{},action{},reset{},recommended{};
        std::vector<gl_setting_info> calibration_options;
        for(uint32_t i=0;i<gl_menu_shared_setting_count(c);++i){gl_setting_info s{};
            if(gl_menu_shared_setting_at(c,i,&s)!=GL_OK||!s.visible)continue;
            if(!std::strcmp(s.id,"calibration.automatic"))automatic=s;
            else if(gl_setting_advanced_group(s.id)==GL_ADVANCED_CALIBRATION)calibration_options.push_back(s);
            else if(!std::strcmp(s.id,"settings.reset"))reset=s;
            else if(!std::strcmp(s.id,"settings.recommended"))recommended=s;
            else if(!std::strcmp(s.id,"calibration.begin")||!std::strcmp(s.id,"calibration.cancel"))action=s;
        }
        gl_diagnostics d{};gl_get_diagnostics(c,&d);
        const bool steam_calibration=d.source==GL_SOURCE_STEAM;
        const char* key=d.calibration_state==GL_CAL_COLLECTING?"calibration.collecting":d.calibration_state==GL_CAL_MOVING?"calibration.moving":
            d.calibration_state==GL_CAL_COMPLETE?"calibration.complete":nullptr;
        char status[512]{},error[512]{};
        if(d.calibration_state==GL_CAL_COUNTDOWN)std::snprintf(status,sizeof(status),"%s %.1f s",gl_text(c,"calibration.countdown"),d.calibration_seconds_remaining);
        else if(key)std::snprintf(status,sizeof(status),"%s",gl_text(c,key));
        const auto saved=gl_get_settings_save_result(c);
        if(saved!=GL_OK&&saved!=GL_UNAVAILABLE)std::snprintf(error,sizeof(error),"%s (%d)",gl_text(c,"ui.save_failed"),saved);
        else if(result!=GL_OK)std::snprintf(error,sizeof(error),"%s (%d)",gl_text(c,"ui.operation_failed"),result);
        const float width=ImGui::GetContentRegionAvail().x,gap=ImGui::GetStyle().ItemSpacing.x;
        const float padding=2*ImGui::GetStyle().FramePadding.x;
        const float label_width=ImGui::CalcTextSize(gl_text(c,"ui.auto_calibration")).x;
        const float calibrate_width=ImGui::CalcTextSize(action.label?action.label:"").x+padding;
        const float options_width=calibration_options.empty()?0:ImGui::CalcTextSize("...").x+padding+gap;
        const bool label_above=!steam_calibration&&label_width+150*scale+calibrate_width+options_width+2*gap>width;
        const float combo_width=width-calibrate_width-options_width-gap-(label_above?0:label_width+gap);
        const float half_width=(width-gap)*.5f;
        const bool stack_actions=recommended.visible&&std::max(ImGui::CalcTextSize(reset.label).x,
            ImGui::CalcTextSize(recommended.label).x)+padding>half_width;
        const float action_width=stack_actions?width:half_width;
        const float calibration_height=steam_calibration?
            std::max(ImGui::GetFrameHeight(),ImGui::CalcTextSize(gl_text(c,"calibration.steamHelp"),nullptr,false,width).y)+gap:
            (1+int(label_above))*ImGui::GetFrameHeightWithSpacing();
        const float height=calibration_height+(1+int(stack_actions))*ImGui::GetFrameHeightWithSpacing()+12*scale+
            (status[0]?ImGui::CalcTextSize(status,nullptr,false,width).y+gap:0)+
            (error[0]?ImGui::CalcTextSize(error,nullptr,false,width).y+gap:0);
        if(measure)return height;
        ImGui::Separator();ImGui::AlignTextToFramePadding();
        if(steam_calibration)ImGui::TextWrapped("%s",gl_text(c,"calibration.steamHelp"));
        else {ImGui::TextUnformatted(gl_text(c,"ui.auto_calibration"));
            if(!label_above)ImGui::SameLine();widget(c,automatic,combo_width);
            if(!calibration_options.empty()){
                ImGui::SameLine();
                if(ImGui::Button("...###calibration-options"))ImGui::OpenPopup("Calibration options");
                help(gl_text(c,"ui.advanced"));
                if(ImGui::BeginPopup("Calibration options")){
                    for(const auto& option:calibration_options){
                        ImGui::TextUnformatted(option.label);
                        help(option.description);
                        widget(c,option,260*scale);
                    }
                    ImGui::EndPopup();
                }
            }
            ImGui::SameLine();widget(c,action,calibrate_width);}
        if(!recommended.visible)ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x-action_width);
        ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0,0,0,0));ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,1.f);
        widget(c,reset,action_width);ImGui::PopStyleVar();ImGui::PopStyleColor();
        if(recommended.visible){if(!stack_actions)ImGui::SameLine();widget(c,recommended,action_width);}
        if(status[0])ImGui::TextWrapped("%s",status);
        if(error[0])ImGui::TextWrapped("%s",error);
        return height;
    }
    void draw(gl_context* c,Host& host,ImVec2 view,float dpi,bool focused){
        if(!host.paused){opened=false;return;}
        const bool entering=!opened;opened=true;
        const float scale=std::clamp(std::max({1.f,dpi,view.y/1080}),.75f,std::max(.75f,std::min(2.5f,view.y/760)));
        ImGui::PushFont(nullptr,18*scale);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(24*scale,22*scale));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(10*scale,7*scale));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(12*scale,10*scale));
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding,ImVec2(10*scale,6*scale));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,10*scale);
        ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(.045f,.085f,.125f,1));
        ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(.085f,.17f,.21f,1));
        ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(.10f,.29f,.31f,1));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(.15f,.43f,.43f,1));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(.19f,.52f,.48f,1));
        ImGui::PushStyleColor(ImGuiCol_CheckMark,ImVec4(.35f,.86f,.75f,1));
        ImGui::PushStyleColor(ImGuiCol_SliderGrab,ImVec4(.35f,.78f,.73f,1));
        ImGui::SetNextWindowPos(ImVec2(view.x*.5f,view.y*.5f),ImGuiCond_Always,ImVec2(.5f,.5f));
        ImGui::SetNextWindowSize(host.gyro_menu?ImVec2(std::min(view.x-40*scale,1120*scale),view.y-96*scale):ImVec2(410*scale,245*scale),ImGuiCond_Always);
        if(entering)ImGui::SetNextWindowFocus();
        ImGui::Begin("Pause###DemoPause",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
        ImGui::BeginDisabled(!focused||gl_panel_open(c));
        const char* current=gl_get_text_language(c);
        const auto* language=drawable_language(current?current:gl_get_language(c));
        const auto text=[&](const char* en,const char* fr){return language&&!std::strcmp(language->code,"fr")?fr:en;};
        if(!host.gyro_menu){
            ImGui::TextUnformatted("PAUSE");ImGui::Separator();
            if(ImGui::Button(text("Resume","Reprendre"),ImVec2(-1,48*scale)))host.paused=false;
            if(entering)ImGui::SetItemDefaultFocus();
            if(ImGui::Button(text("Gyro settings","Réglages gyro"),ImVec2(-1,48*scale))){host.gyro_menu=true;select_tab=true;}
        }else{
            if(ImGui::Button(text("Back","Retour")))host.gyro_menu=false;
            ImGui::SameLine();ImGui::TextUnformatted(text("GYRO SETTINGS","RÉGLAGES GYRO"));
            ImGui::SameLine(ImGui::GetWindowWidth()-190*scale);ImGui::SetNextItemWidth(165*scale);
            const auto* selected_language=drawable_language(gl_get_language(c));
            if(ImGui::BeginCombo("##language",selected_language?selected_language->name:languages[0].name)){
                for(const auto& option:languages){
                    if(!option.drawable())continue;
                    const bool selected=selected_language==&option;
                    if(ImGui::Selectable(option.name,selected)&&!selected)result=gl_set_language(c,option.code);
                    if(selected)ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            const MenuText menu_text(c);
            ImGui::Separator();controllers(c);
            if(gyro_profile_widgets::controller_connected(c)){
            if(!gl_menu_tab_setting_count(c,tab_id)){gl_menu_tab tab{};if(gl_menu_tab_at(c,0,&tab)==GL_OK)tab_id=tab.id;select_tab=true;}
            const float footer=calibration(c,scale,true);
            if(ImGui::BeginTabBar("NativeViews",ImGuiTabBarFlags_FittingPolicyScroll)){
                for(uint32_t i=0;i<gl_menu_tab_count(c);++i){gl_menu_tab tab{};gl_menu_tab_at(c,i,&tab);
                    const auto label=std::string(tab.label)+"###native-view-"+std::to_string(tab.id);
                    const bool requested=select_tab&&tab_id==tab.id;
                    if(ImGui::BeginTabItem(label.c_str(),nullptr,requested?ImGuiTabItemFlags_SetSelected:0)){
                        if(requested)select_tab=false;
                        if(!select_tab)tab_id=tab.id;
                        if(ImGui::BeginChild("NativeRows",ImVec2(0,-footer),ImGuiChildFlags_NavFlattened,ImGuiWindowFlags_AlwaysVerticalScrollbar))rows(c,tab.id,scale);
                        ImGui::EndChild();ImGui::EndTabItem();
                    }
                }
                ImGui::EndTabBar();
            }
            calibration(c,scale);
            }
        }
        ImGui::EndDisabled();ImGui::End();ImGui::PopStyleColor(7);ImGui::PopStyleVar(5);ImGui::PopFont();
    }
};
}

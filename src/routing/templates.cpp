#include "inputhub/routing/templates.hpp"
#include <algorithm>
#include <stdexcept>

namespace inputhub::routing {
std::vector<std::string> template_names(){return {"generic_osc","resolume","madmapper","ableton_live","bitwig","touchdesigner"};}
DestinationTemplate make_template(const std::string& name,const std::shared_ptr<Destination>& destination){
    if(!destination)throw std::invalid_argument("Template destination required");
    const auto names=template_names();if(std::find(names.begin(),names.end(),name)==names.end())throw std::invalid_argument("Unknown destination template");
    DestinationTemplate result;result.name=name;
    result.description="Editable starting routes for "+name+"; set target ports and application address mapping before use.";
    auto add=[&](std::string suffix,std::string source){
        RouteConfig route;route.id=name+"_"+suffix;route.source_path=std::move(source);
        route.address=name=="generic_osc"?route.source_path:"/inputhub/"+suffix;
        route.destination=destination;result.routes.push_back(std::move(route));};
    add("focus_x","/ih/v1/interaction/focus_x");
    add("focus_y","/ih/v1/interaction/focus_y");
    add("energy","/ih/v1/interaction/energy");
    add("trigger","/ih/v1/interaction/trigger");
    return result;
}
}

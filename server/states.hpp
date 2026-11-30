#pragma once
#include <string_view>
inline bool allowed(std::string_view from,std::string_view to,bool staff){
 if(!staff) return from=="pending" && to=="cancelled";
 return (from=="pending" && (to=="cooking" || to=="rejected")) || (from=="cooking" && to=="ready") || (from=="ready" && to=="done");
}

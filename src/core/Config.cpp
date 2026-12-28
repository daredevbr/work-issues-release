#include "Config.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <stdexcept>

namespace wi {
namespace {
std::string trim(std::string_view s) {
    const auto first = s.find_first_not_of(" \t\r");
    if (first == s.npos) return {};
    return std::string(s.substr(first, s.find_last_not_of(" \t\r")-first+1));
}
std::runtime_error invalid(std::string_view key) {
    return std::runtime_error("Invalid or missing key: " + std::string(key));
}
}

Strings readKeys(const std::filesystem::path& path) {
    std::ifstream input(path,std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open " + path.filename().string());
    Strings keys;
    std::string line;
    size_t n=0;
    while (std::getline(input,line)) {
        if (++n == 1 && line.starts_with("\xEF\xBB\xBF")) line.erase(0,3);
        line=trim(line);
        if (line.empty() || line[0]=='#' || line[0]==';' ||
            (line.front()=='[' && line.back()==']')) continue;
        auto sep=line.find('=');
        if (sep == line.npos) throw invalid("line " + std::to_string(n));
        std::string key=trim(line.substr(0,sep));
        std::string value=trim(line.substr(sep+1));
        if (key.empty() || value.empty() || value.size()>255 ||
            std::any_of(value.begin(),value.end(),[](unsigned char c) { return c < 32 || c == 127; }) ||
            !keys.emplace(key,value).second) throw invalid(key);
    }
    if (input.bad()) throw std::runtime_error("Read error");
    return keys;
}

Settings loadSettings(const std::filesystem::path& file) {
    auto entries=readKeys(file);
    auto value = [&](const char* key) {
        auto it=entries.find(key);
        if (it == entries.end()) throw invalid(key);
        auto result=it->second;
        entries.erase(it);
        return result;
    };
    auto number = [&](const char* key,u32 lo,u32 hi) {
        const auto str=value(key);
        u32 result{};
        auto [end,error]=std::from_chars(str.data(),str.data()+str.size(),result);
        if (error != std::errc{} || end != str.data()+str.size() || result<lo || result>hi)
            throw invalid(key);
        return result;
    };
    auto toggle = [&](const char* key) {
        const auto str=value(key);
        if (str=="true") return true;
        if (str=="false") return false;
        throw invalid(key);
    };
    Settings s;
    const auto lang=value("Language");
    if (lang=="pt-BR" || lang=="pt") s.language=Language::Portuguese;
    else if (lang=="en") s.language=Language::English;
    else if (lang!="auto") throw invalid("Language");
    const auto gate=value("Unlock");
    if (gate=="welcome") s.gate=Gate::Welcome;
    else if (gate=="dealer") s.gate=Gate::Dealer;
    else if (gate=="boobie") s.gate=Gate::Boobie;
    else throw invalid("Unlock");

    const auto guests=value("Guests");
    if (guests=="men") s.menOnly=true;
    else if (guests=="all") s.menOnly=false;
    else throw invalid("Guests");
    s.phoneTile=toggle("PhoneTile");
    s.blockWithJason=toggle("BlockWithJason");
    s.directExtras=toggle("DirectExtras");
    s.groupTips=toggle("TipsForGroup");
    if (entries.contains("TipsForPrivate")) s.privateTips=toggle("TipsForPrivate");
    s.requireClimax=toggle("RequireClimax");
    s.diagnostics=toggle("Diagnostics");
    s.tipLow=number("TipMin",1,100000);
    s.tipHigh=number("TipMax",s.tipLow,100000);
    s.tipMs=number("TipSeconds",1,600)*1000;
    s.privateFee=number("PrivateFee",1,1000000);
    s.extraFee=number("ExtraFee",1,1000000);
    const char* const suffixes[]={"Hearts","Nine","Delights"};
    for (size_t i=0;i<s.clubFees.size();++i) {
        const auto dance=std::string("PrivateFee")+suffixes[i];
        const auto extra=std::string("ExtraFee")+suffixes[i];
        if (entries.contains(dance)) s.clubFees[i].dance=number(dance.c_str(),1,1000000);
        if (entries.contains(extra)) s.clubFees[i].extra=number(extra.c_str(),1,1000000);
    }
    s.privateMs=number("PrivateSeconds",10,900)*1000;
    s.minExtraMs=number("MinExtraSeconds",0,3600)*1000;
    s.hugMs=number("HugSeconds",1,60)*1000;
    s.kissMs=number("KissSeconds",1,60)*1000;
    s.offerPauseMs=number("OfferCooldownSeconds",0,3600)*1000;
    s.exitGraceMs=number("LeaveGraceSeconds",0,10)*1000;
    s.acceptPercent=number("AcceptancePercent",0,100);
    if (!entries.empty()) throw invalid(entries.begin()->first);
    return s;
}

Text::Text(const std::filesystem::path& folder)
    : en_(readKeys(folder/"en.ini")), pt_(readKeys(folder/"pt-BR.ini")) {
    if (en_.empty() || en_.size()!=pt_.size()) throw invalid("locales");
    for (auto& [key,en] : en_) {
        if (!pt_.contains(key) || (pt_.at(key).find("{cash}")!=std::string::npos) !=
                                  (en.find("{cash}")!=std::string::npos)) throw invalid(key);
    }
}

const std::string& Text::operator()(std::string_view key) const {
    const auto& table=portuguese_?pt_:en_;
    const auto it=table.find(key);
    if (it!=table.end()) return it->second;
    throw invalid(key);
}

std::string Text::amount(std::string_view key, Money value) const {
    std::string out=(*this)(key);
    if (auto pos=out.find("{cash}"); pos!=out.npos) out.replace(pos,6,"$"+std::to_string(value));
    return out;
}
std::string Text::exhausted(u64 availableAt) const {
    std::string out=(*this)("exhausted");
    if (auto pos=out.find("{time}"); pos!=out.npos) {
        // The story calendar reserves zero. A custom string may omit the hint.
        std::string hint;
        if (availableAt) {
            const auto minute=(availableAt-1)%1440;
            auto two=[](u64 n){return std::to_string(100+n).substr(1);};
            hint=" ("+two(minute/60)+":"+two(minute%60)+")";
        }
        if (out.size()-6+hint.size()>255) hint.clear();
        out.replace(pos,6,hint);
    }
    return out;
}
std::string Text::line(std::string_view key, u32 index) const {
    return (*this)(std::string(key) + "." + std::to_string(1+(index%3)));
}
}

#include "ncbind.hpp"
#include <set>

// static変数の実体

// auto register 先頭ポインタ
ncbAutoRegister::ThisClassT const*
ncbAutoRegister::_top[ncbAutoRegister::LINE_COUNT] = NCB_INNER_AUTOREGISTER_LINES_INSTANCE;

std::map<ttstr, ncbAutoRegister::INTERNAL_PLUGIN_LISTS > ncbAutoRegister::_internal_plugins;

bool ncbAutoRegister::LoadModule(const ttstr &_name)
{
	ttstr name = _name.AsLowerCase();
	// wamsoft's PackinOne.dll bundles several plugins in one file; load the
	// built-in modules it is known to contain (those krkr2 implements).
	if (name == TJS_W("packinone.dll")) {
		static const tjs_char *const members[] = {
			TJS_W("addfont.dll"), TJS_W("csvparser.dll"), TJS_W("fstat.dll"),
			TJS_W("layerexbtoa.dll"), TJS_W("layereximage.dll"),
			TJS_W("savestruct.dll"), TJS_W("scriptsex.dll"),
			TJS_W("tjsdatapack.dll"),
		};
		for (const tjs_char *member : members)
			LoadModule(member);
		TVPRegisteredPlugins.insert(name);
		return true;
	}
	// already load
    if (TVPRegisteredPlugins.find(name) != TVPRegisteredPlugins.end())
		return true;
	auto it = _internal_plugins.find(name);
	if (it != _internal_plugins.end()) {
		for (const auto & plugin_list : it->second.lists) {
            for (auto i : plugin_list) {
				i->Regist();
			}
		}
		TVPRegisteredPlugins.insert(name);
		return true;
	}
	return false;
}

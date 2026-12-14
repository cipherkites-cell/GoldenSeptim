// The Golden Septim: the Daedric Wheel's page (1.06). See dwheel.h.
#include "pch.h"

#include "MagelightUI_API.h"
#include "dwheel.h"
#include "members.h"

#include <cstdlib>
#include <filesystem>
#include <functional>
#include <format>
#include <string>

namespace casino   // main.cpp
{
	int  Gold();
	const MAGELIGHT_API::MagelightApi4* UiApi();
	void PadPage(MAGELIGHT_API::ViewId a_view, bool a_cursor);
	MAGELIGHT_API::ModId  UiMod();
	MAGELIGHT_API::Result CreateView(MAGELIGHT_API::ModId a_mod, MAGELIGHT_API::ViewDesc* a_vd, MAGELIGHT_API::ViewId* a_out);
	void RunGame(std::function<void()> a_task);
	std::string DaedricSpin(int a_stake);
	int  DaedricPay(int a_seg);
	int  DaedricCap();
}

namespace casino::dwheel
{
	namespace
	{
		namespace ML = MAGELIGHT_API;
		const ML::MagelightApi4* g_ui = nullptr;
		ML::ViewId               g_page = 0;
		bool                     g_ready = false, g_open = false;
		std::string              g_msg;
		std::string Json()
		{
			std::string pays;
			for (int i = 0; i < 16; ++i) pays += std::format("{}{}", i ? "," : "", casino::DaedricPay(i));
			std::string m;
			for (const char ch : g_msg) { if (ch == '"' || ch == '\\') m += '\\'; m += ch; }
			return std::format(R"({{"gold":{},"cap":{},"pays":[{}],"msg":"{}"}})", casino::Gold(), casino::DaedricCap(), pays, m);
		}
		void Refresh() { if (g_ui && g_page && g_open) g_ui->InvokeJS(g_page, ("window.gsDWheel && window.gsDWheel(" + Json() + ")").c_str()); }
		void Close()
		{
			if (!g_ui || !g_page) return;
			if (g_open && g_ui->GetUIModeOwner && g_ui->GetUIModeOwner() == casino::UiMod()) g_ui->ReleaseUIMode(casino::UiMod());
			g_open = false;
			g_ui->ShowView(g_page, false);
		}
	}

	bool Open()
	{
		if (!g_ui || !g_page || !g_ready) return false;
		g_msg.clear();
		g_ui->InvokeJS(g_page, ("window.gsDWheel && window.gsDWheel(" + Json() + ")").c_str());
		g_ui->ShowView(g_page, true);
		if (g_ui->RequestUIMode(g_page, ML::kUIModeFlagPause | ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) { g_ui->ShowView(g_page, false); return true; }
		g_open = true;
		return true;
	}

	void SetupViews()
	{
		g_ui = casino::UiApi();
		if (!g_ui) return;
		wchar_t exe[MAX_PATH]{};
		::GetModuleFileNameW(nullptr, exe, MAX_PATH);
		const auto u = (std::filesystem::path(exe).parent_path() / L"Data" / L"Magelight" / L"GoldenSeptim" / L"dwheel.html").u8string();
		const std::string page(reinterpret_cast<const char*>(u.data()), u.size());
		ML::ViewDesc vd{};
		vd.size = sizeof(vd);
		vd.name = "dwheel";
		vd.htmlPath = page.c_str();
		vd.fullscreen = true;
		vd.clickThrough = false;
		vd.startVisible = false;
		vd.layer = ML::Layer::Popup;
		if (casino::CreateView(casino::UiMod(), &vd, &g_page) != ML::Result::Ok || !g_page) {
			logger::error("dwheel: could not create {}: {}", page, g_ui->GetLastErrorMessage(casino::UiMod()));
			g_page = 0;
			return;
		}
		casino::PadPage(g_page, true);
		g_ui->RegisterJSListenerEx(g_page, "gsDWheelMsg", [](ML::ViewId, const char* a_arg, void*) {
			const std::string msg = a_arg ? a_arg : "";
			casino::RunGame([msg]() {
				if (msg == "close") { Close(); return; }
				if (msg.rfind("spin;", 0) == 0) {
					const std::string why = casino::DaedricSpin(std::atoi(msg.c_str() + 5));
					if (why.empty()) Close();
					else { g_msg = why; Refresh(); }
				}
			});
		}, nullptr);
		casino::ClickSounds(g_page);
		logger::info("Magelight UI: the Daedric Wheel's page {}", page);
	}
	bool OnUIEvent(const ML::EventData* a_event)
	{
		if (!a_event || !g_ui || !g_page || a_event->view != g_page) return false;
		if (a_event->type == ML::Event::ViewDomReady) g_ready = true;
		else if (a_event->type == ML::Event::UIModeExited) { g_open = false; g_ui->ShowView(g_page, false); }
		else if (a_event->type == ML::Event::ViewLoadFailed) { logger::error("dwheel page did not load: {}", a_event->detail ? a_event->detail : ""); g_page = 0; }
		else if (a_event->type == ML::Event::ConsoleMessage && a_event->x >= 2) logger::warn("dwheel page error (line {}): {}", a_event->y, a_event->detail ? a_event->detail : "");
		return true;
	}
}

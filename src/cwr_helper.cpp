#include "cwr_helper.h"

namespace winralter {
	namespace {
		std::filesystem::path known_folder(REFKNOWNFOLDERID id) {
			PWSTR folder = nullptr;
			const HRESULT result = SHGetKnownFolderPath(id, 0, nullptr, &folder);
			const std::filesystem::path path = SUCCEEDED(result) ? folder : L"";
			CoTaskMemFree(folder);
			return path;
		}

		std::filesystem::path history_destination() {
			const auto local_app_data = known_folder(FOLDERID_LocalAppData);
			if (local_app_data.empty())
				return {};
			return local_app_data / L"WinRAlter" / L"winralter.ini";
		}

		std::filesystem::path history_source(const std::filesystem::path& destination) {
			std::error_code error;
			if (!destination.empty() && (std::filesystem::exists(destination, error) || error))
				return destination;

			std::wstring module_path(MAX_PATH, L'\0');
			while (true) {
				const DWORD length = GetModuleFileNameW(
					nullptr, module_path.data(), static_cast<DWORD>(module_path.size()));
				if (length == 0)
					break;
				if (length < module_path.size()) {
					module_path.resize(length);
					const auto portable = std::filesystem::path(module_path).parent_path() / L"winralter.ini";
					if (std::filesystem::exists(portable, error) || error)
						return portable;
					break;
				}
				module_path.resize(module_path.size() * 2);
			}

			const auto documents = known_folder(FOLDERID_Documents);
			return documents.empty() ? destination : documents / L"winralter.ini";
		}

		bool rewrite_history(const std::filesystem::path& destination,
			const std::vector<std::string>& lines) {
			if (destination.empty())
				return false;

			std::error_code error;
			std::filesystem::create_directories(destination.parent_path(), error);
			if (error)
				return false;

			auto temporary = destination;
			temporary.replace_extension(L".inf");
			std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
			if (!output)
				return false;
			for (const auto& entry : lines)
				output << entry << '\n';
			output.close();

			if (output && MoveFileExW(temporary.c_str(), destination.c_str(),
				MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
				return true;

			std::filesystem::remove(temporary, error);
			return false;
		}

		bool expand_environment(std::wstring& text) {
			if (text.find(L'%') == std::wstring::npos)
				return true;

			DWORD size = ExpandEnvironmentStringsW(text.c_str(), nullptr, 0);
			while (size != 0) {
				std::wstring expanded(size, L'\0');
				const DWORD length = ExpandEnvironmentStringsW(text.c_str(), expanded.data(), size);
				if (length != 0 && length <= size) {
					expanded.resize(length - 1);
					text.swap(expanded);
					return true;
				}
				size = length;
			}
			return false;
		}
	}

	static CString shell_error_text(const DWORD error) {
		switch (error) {
		case ERROR_FILE_NOT_FOUND:
			return L"The specified program or file was not found.";
		case ERROR_PATH_NOT_FOUND:
			return L"The specified path was not found.";
		case ERROR_ACCESS_DENIED:
			return L"Access was denied. Try Ctrl+Enter to run as Administrator.";
		case ERROR_BAD_EXE_FORMAT:
			return L"The selected file is not a valid Windows application.";
		default:
			break;
		}

		WCHAR buffer[512]{};
		const DWORD length = FormatMessageW(
			FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
			nullptr,
			error,
			MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
			buffer,
			static_cast<DWORD>(std::size(buffer)),
			nullptr);

		if (length != 0) {
			CString message(buffer, static_cast<int>(length));
			message.Trim();
			return message;
		}

		return L"Windows could not start the command.";
	}

	bool cwr_helper::execute_file(const ccombo_completion* m_combobox) {
		CStringW command;
		m_combobox->GetWindowText(command);
		command.Trim();
		if (command.IsEmpty())
			return false;

		/* После пути к .exe в кавычках - идут аргументы
		   Если команда без кавычек, то первый пробел считаем разделителем от параметра */
		std::wstring text(command.GetString());
		std::wstring executable;
		std::wstring parameters;
		if (!text.empty() && text.front() == L'"') {
			const size_t closing_quote = text.find(L'"', 1);
			if (closing_quote == std::wstring::npos) {
				AfxMessageBox(
					L"Unable to start the command because the executable path has an unmatched quote.",
					MB_OK | MB_ICONWARNING);
				return false;
			}
			executable = text.substr(1, closing_quote - 1);
			parameters = text.substr(closing_quote + 1);
			const size_t first = parameters.find_first_not_of(L" 	");
			parameters = first == std::wstring::npos ? L"" : parameters.substr(first);
		}
		else {
			const size_t first_space = text.find_first_of(L" 	");
			executable = text.substr(0, first_space);
			if (first_space != std::wstring::npos) {
				const size_t first = text.find_first_not_of(L" 	", first_space);
				parameters = first == std::wstring::npos ? L"" : text.substr(first);
			}
		}
		// Split first so spaces in an expanded path stay within the executable name.
		if (!expand_environment(executable) || !expand_environment(parameters)) {
			AfxMessageBox(L"Unable to expand environment variables.", MB_OK | MB_ICONERROR);
			return false;
		}
		if (executable.empty())
			return false;

		// Control Panel applets accept comma selectors through control.exe.
		static const std::wregex applet_with_selector(
			LR"(^(.+?\.cpl)(,.*)$)", std::regex_constants::icase);
		std::wsmatch applet_match;
		if (std::regex_match(executable, applet_match, applet_with_selector)) {
			std::wstring applet = applet_match[1].str();
			if (applet.find_first_of(L" \t") != std::wstring::npos)
				applet = L'"' + applet + L'"';
			applet += applet_match[2].str();
			if (!parameters.empty())
				applet += L' ' + parameters;

			wchar_t system_directory[MAX_PATH];
			const UINT length = GetSystemDirectoryW(system_directory, MAX_PATH);
			if (length == 0 || length >= MAX_PATH) {
				AfxMessageBox(L"Unable to locate the Windows Control Panel.", MB_OK | MB_ICONERROR);
				return false;
			}
			executable = std::wstring(system_directory, length) + L"\\control.exe";
			parameters = std::move(applet);
		}

		SHELLEXECUTEINFOW info{};
		info.cbSize = sizeof(info);
		info.fMask = SEE_MASK_FLAG_NO_UI;
		info.hwnd = m_combobox->GetSafeHwnd();
		const bool run_as_admin = (::GetKeyState(VK_CONTROL) < 0);
		info.lpVerb = run_as_admin ? L"runas" : nullptr;
		info.lpFile = executable.c_str();
		info.lpParameters = parameters.empty() ? nullptr : parameters.c_str();
		info.lpDirectory = nullptr;
		info.nShow = SW_SHOWNORMAL;

		if (ShellExecuteExW(&info))
			return true;

		const DWORD error = GetLastError();
		if (error != ERROR_CANCELLED) {
			CString message = L"Unable to start the command.";
			message += L"\n\n";
			message += shell_error_text(error);
			message.AppendFormat(L"\n\nWindows error %lu.", error);
			AfxMessageBox(message, MB_OK | MB_ICONERROR);
		}
		return false;
	}

	void cwr_helper::browse_file(ccombo_completion* m_combobox)	{
		const HRESULT init_result = CoInitializeEx(
			nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

		if (init_result == RPC_E_CHANGED_MODE) {
			AfxMessageBox(
				L"Unable to open the file picker because this thread uses an incompatible COM apartment.",
				MB_OK | MB_ICONERROR);
			return;
		}

		if (FAILED(init_result)) {
			AfxMessageBox(
				L"Unable to initialize the Windows file picker.",
				MB_OK | MB_ICONERROR);
			return;
		}

		const HWND owner = m_combobox->GetParent()->GetSafeHwnd();
		CComPtr<IFileOpenDialog> file_open;
		HRESULT hr = CoCreateInstance(
			CLSID_FileOpenDialog,
			nullptr,
			CLSCTX_INPROC_SERVER,
			IID_PPV_ARGS(&file_open));

		if (SUCCEEDED(hr)) {
			DWORD options = 0;
			if (SUCCEEDED(file_open->GetOptions(&options)))
				file_open->SetOptions(
					options | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_FORCEFILESYSTEM);

			hr = file_open->Show(owner);
			if (SUCCEEDED(hr)) {
				CComPtr<IShellItem> item;
				hr = file_open->GetResult(&item);

				if (SUCCEEDED(hr)) {
					PWSTR file_path = nullptr;
					hr = item->GetDisplayName(SIGDN_FILESYSPATH, &file_path);

					if (SUCCEEDED(hr) && file_path != nullptr) {
						CString command(file_path);
						CoTaskMemFree(file_path);

						if (command.Find(_T(' ')) != -1 &&
							(command.IsEmpty() || command[0] != _T('"')))
						{
							command = _T('"') + command + _T('"');
						}

						m_combobox->SetWindowText(command);
						m_combobox->SetFocus();
						m_combobox->SetEditSel(command.GetLength(), -1);
					}
				}
			}
		}

		if (hr != HRESULT_FROM_WIN32(ERROR_CANCELLED) && FAILED(hr)) {
			CString message;
			message.Format(L"Unable to open the file picker (HRESULT 0x%08lX).", hr);
			AfxMessageBox(message, MB_OK | MB_ICONERROR);
		}

		CoUninitialize();
	}

	void cwr_helper::load_cmd_from_file(ccombo_completion* m_combobox)	{
	    m_combobox->ResetContent();
	
	    const auto source = history_source(history_destination());
	    std::ifstream input_stream(source, std::ios::binary);
	    if (!input_stream) {
	        std::error_code error;
	        if (std::filesystem::exists(source, error) || error)
	            AfxMessageBox(
	                L"Unable to read the command history.",
	                MB_OK | MB_ICONWARNING);
	        return;
	    }

	    std::vector<CStringW> commands;
	    std::string line;
	
	    while (std::getline(input_stream, line)) {
	        if (!line.empty() && line.back() == '\r')
	            line.pop_back();
	
	        if (line.empty())
	            continue;
	
	        CStringW command(CA2W(line.c_str(), CP_UTF8));
	
	        bool duplicate = false;
	        for (const auto& existing : commands) {
	            if (existing == command) {
	                duplicate = true;
	                break;
	            }
	        }
	
	        if (!duplicate)
	            commands.push_back(command);
	    }
	
	    /* Add newest commands first */
	    for (auto it = commands.rbegin(); it != commands.rend(); ++it)
	        m_combobox->AddString(*it);
	
	    /* Select the newest command as the current combo-box item */
	    if (m_combobox->GetCount() > 0)
	        m_combobox->SetCurSel(0);
	    else
	        m_combobox->SetWindowText(L"");
	}

	bool cwr_helper::save_cmd_to_file(const CString& cmd_to_save) {
		CStringW command(cmd_to_save);
		command.Trim();
		if (command.IsEmpty())
			return false;

		CT2A utf8_command(command, CP_UTF8);
		const std::string command_utf8(utf8_command);
		const auto destination = history_destination();
		const auto source = history_source(destination);
		std::error_code error;
		std::ifstream input(source, std::ios::binary);
		if (!input && (std::filesystem::exists(source, error) || error))
			return false;

		std::vector<std::string> lines;
		std::string line;
		while (std::getline(input, line)) {
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (!line.empty() && line != command_utf8)
				lines.push_back(line);
		}
		if (input.bad())
			return false;
		input.close();
		lines.push_back(command_utf8);
		return rewrite_history(destination, lines);
	}

	void cwr_helper::remove_cmd_from_file(const CString& remove_command, ccombo_completion* m_combobox) {
		CT2A utf8_remove(remove_command, CP_UTF8);
		const std::string command_utf8(utf8_remove);
		const auto destination = history_destination();
		std::ifstream input(history_source(destination), std::ios::binary);
		if (!input)
			return;

		std::vector<std::string> lines;
		std::string line;
		while (std::getline(input, line)) {
			if (!line.empty() && line.back() == '\r')
				line.pop_back();
			if (!line.empty() && line != command_utf8)
				lines.push_back(line);
		}
		if (input.bad())
			return;
		input.close();

		if (rewrite_history(destination, lines))
			load_cmd_from_file(m_combobox);
		else
			AfxMessageBox(L"Unable to update the command history.", MB_OK | MB_ICONWARNING);
	}
}

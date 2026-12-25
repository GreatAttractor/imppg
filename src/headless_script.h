/*
ImPPG (Image Post-Processor) - common operations for astronomical stacks and other images
Copyright (C) 2026 Filip Szczerek <ga.software@yahoo.com>

This file is part of ImPPG.

ImPPG is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

ImPPG is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with ImPPG.  If not, see <http://www.gnu.org/licenses/>.

File description:
    Headless script execution header.
*/

#pragma once

#include "scripting/script_image_processor.h"
#include "scripting/script_runner.h"

#include <future>
#include <memory>
#include <wx/event.h>
#include <wx/string.h>

namespace scripting
{

/// Runs a script without any window: messages go to standard output, errors to standard error.
///
/// Image processing always uses the CPU back end, because the OpenGL one needs a window for its context.
///
class HeadlessScript: public wxEvtHandler
{
public:
    /// Starts the script; returns `false` if it cannot be opened. The main loop has to be run afterwards;
    /// it is exited when the script ends.
    bool Start(const wxString& scriptPath);

    /// Returns `true` if the script has ended without errors.
    bool Succeeded() const { return m_Finished && !m_Failed; }

    ~HeadlessScript() override;

private:
    void OnRunnerMessage(wxThreadEvent& event);

    std::promise<void> m_StopScript;
    std::unique_ptr<ScriptImageProcessor> m_Processor;
    std::unique_ptr<ScriptRunner> m_Runner;
    int m_LastPermille{-1};
    bool m_Failed{false};
    bool m_Finished{false};
};

}

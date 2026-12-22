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
    Headless script execution implementation.
*/

#include "appconfig.h"
#include "backend/backend.h"
#include "common/common.h"
#include "headless_script.h"
#include "scripting/interop.h"

#include <fstream>
#include <iostream>
#include <wx/app.h>

namespace scripting
{

bool HeadlessScript::Start(const wxString& scriptPath)
{
    auto scriptStream = std::make_unique<std::ifstream>(ToFsPath(scriptPath), std::ios::binary);
    if (!scriptStream->is_open())
    {
        std::cerr << "error: failed to open script file " << scriptPath.ToStdString(wxConvUTF8) << std::endl;
        return false;
    }

    m_Processor = std::make_unique<ScriptImageProcessor>(
        imppg::backend::CreateCpuBmpProcessingBackend(),
        Configuration::NormalizeFITSValues
    );

    Bind(wxEVT_THREAD, &HeadlessScript::OnRunnerMessage, this);
    wxTheApp->Bind(wxEVT_IDLE, &ScriptImageProcessor::OnIdle, m_Processor.get());

    m_Runner = std::make_unique<ScriptRunner>(std::move(scriptStream), *this, m_StopScript.get_future());
    m_Runner->Run();

    return true;
}

HeadlessScript::~HeadlessScript()
{
    if (m_Processor)
    {
        wxTheApp->Unbind(wxEVT_IDLE, &ScriptImageProcessor::OnIdle, m_Processor.get());
    }
    m_Runner.reset(); // waits for the thread to end
}

void HeadlessScript::OnRunnerMessage(wxThreadEvent& event)
{
    auto payload = event.GetPayload<ScriptMessagePayload>();

    const auto handler = Overload{
        [&](const contents::None&) {},

        [&](const contents::Error& contents) {
            std::cerr << "error: " << contents.message << std::endl;
            m_Failed = true;
            m_Processor->AbortProcessing();
        },

        [&](const contents::Warning& contents) {
            std::cerr << "warning: " << contents.message << std::endl;
        },

        [&](const contents::ScriptFinished&) {
            m_Runner->Wait();
            m_Finished = true;
            wxTheApp->ExitMainLoop();
        },

        [&](const contents::Progress& contents) {
            // one line per 0.1%, so that a caller reading the output is not flooded
            const int permille = static_cast<int>(1000 * contents.fraction);
            if (permille != m_LastPermille)
            {
                m_LastPermille = permille;
                std::cout << "progress: " << contents.fraction << std::endl;
            }
        },

        [&](const contents::PrintMessage& contents) {
            std::cout << contents.message.ToStdString(wxConvUTF8) << std::endl;
        },

        [&](const auto& contents) {
            // We need to make copies first, because in `StartProcessing` invocation we also move from `payload`,
            // and function argument evaluation order is unspecified.
            MessageContents contentsCopy = contents;
            auto heartbeat = payload.GetHeartbeat();
            m_Processor->StartProcessing(
                std::move(contentsCopy),
                heartbeat,
                [payload = std::move(payload)](FunctionCallResult result) mutable {
                    payload.SignalCompletion(std::move(result));
                }
            );
        }
    };

    std::visit(handler, payload.GetContents());
}

}

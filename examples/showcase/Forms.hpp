#pragma once
#include <kit/Workspace.hpp>

// One dialog and one draft per invocation. All work, including batch previews,
// belongs to the UI thread; Escape invalidates the job along with its inputs.
class Forms
{
    kit::Host &host;
    kit::Router &router;
    kit::View &ui;
    Rml::Element &layer;
    std::unique_ptr<kit::Dialog> dialog;
    std::vector<std::unique_ptr<kit::DecimalDraft>> drafts;
    std::array<std::vector<double>, 4> saved{{{}, {1.00000000000001, .25}, {2., 1., 3.},
                                              std::vector<double>(96, .5)}};
    std::vector<double> delays{.1, .2, .3};
    std::string &name;
    std::string focused;
    std::optional<size_t> error;
    std::vector<double> checked;
    int mode = 0;
    size_t processed = 0;
    double total = 0.;
    bool running = false, batchDelay = false;

    const char *tr(const char *en, const char *zh) const { return router.chinese ? zh : en; }
    static std::string field(size_t i) { return "formValue" + std::to_string(i); }
    void status(const std::string &text, bool invalid = false)
    {
        ui.text("formStatus", text);
        ui.get("formStatus").SetClass("invalid", invalid);
    }
    void fail(size_t index, const char *message)
    {
        error = index;
        auto id = field(index);
        ui.input(id).SetClass("invalid", true);
        if (mode == 3)
            status(std::format("{} {}: {}", tr("Clip", "片段"), index + 1, message), true);
        else
            status(message, true);
        dialog->locate(id);
    }
    void release()
    {
        if (dialog && dialog->open())
            router.dismiss();
        running = false;
        dialog.reset();
        drafts.clear();
        layer.SetInnerRML("");
    }
    void preview(kit::Canvas &area)
    {
        const auto size = area.size();
        const float s = host.context().GetDensityIndependentPixelRatio();
        area.rect(0, 0, size.x, size.y, ui.colors.canvas);
        double sum = 0;
        for (auto &d : drafts)
            sum += d->read().value_or(0.);
        if (sum <= 0)
            return;
        float x = 0;
        auto *focus = host.context().GetFocusElement();
        for (size_t i = 0; i < drafts.size(); ++i)
        {
            auto ink = focus == &ui.input(field(i)) ? ui.colors.accent : ui.colors.selected;
            float width = float(drafts[i]->read().value_or(0.) / sum) * size.x;
            if (width > 2 * s)
                area.rect(x + s, 12 * s, width - 2 * s, size.y - 24 * s, ink);
            area.line({x, 8 * s}, {x, size.y - 8 * s}, 2 * s, ui.colors.accent);
            x += width;
        }
    }

  public:
    Forms(kit::Host &h, kit::Router &r, kit::View &v, std::string &takeName)
        : host(h), router(r), ui(v), layer(*v.get("menu").GetOwnerDocument()->AppendChild(
              v.get("menu").GetOwnerDocument()->CreateElement("div"))), name(takeName)
    {
        layer.SetId("formsLayer");
        layer.SetClassNames("overlay scrim hidden");
    }
    ~Forms()
    {
        release();
        layer.GetParentNode()->RemoveChild(&layer);
    }
    void open(int kind, bool mixed = false)
    {
        if (kind < 0 || kind > 3)
            throw std::out_of_range("Form template");
        release();
        mode = kind;
        batchDelay = mixed && kind == 1;
        checked.clear();
        processed = 0;
        focused.clear();
        error.reset();
        const char *styles[]{"kitPrompt", "kitParameters", "kitPreview", "kitWorkflow"};
        const char *titles[]{tr("Rename take", "重命名片段"), tr("Playback parameters", "播放参数"),
                             tr("Preview sequence timing", "预览片段时长比例"), tr("Review batch duration", "核对批量时长")};
        std::string html = std::format(
            R"(<div class="pop kitForm {}"><div class="kitFormTitle">{}</div><div class="kitFormBody" id="formBody">)",
            styles[kind], batchDelay ? tr("Edit clip delays", "批量编辑延迟") : titles[kind]);
        const auto &values = batchDelay ? delays : saved[kind];
        const size_t count = kind && !batchDelay ? values.size() : 1;
        for (size_t i = 0; i < count; ++i)
        {
            std::string label = batchDelay ? tr("Delay (3 clips)", "延迟（3 个片段）") : kind == 0 ? tr("Name", "名称") :
                kind == 1 ? (i ? tr("Delay", "延迟") : tr("Duration", "时长")) :
                            std::format("{} {}", tr("Clip", "片段"), i + 1);
            html += std::format(
                R"(<div class="kitFormRow"><div class="name">{}</div><input type="text" id="{}"/><div class="unit">{}</div></div>)",
                label, field(i), kind ? "s" : "");
        }
        if (kind == 2)
            html += R"(<canvas style="position:relative;width:98%;height:132dp;pointer-events:none;" id="formPreview"/>)";
        html += R"(</div><div class="kitFormStatus" id="formStatus"/><div class="kitFormFooter"><button id="formCancel" class="cancel"/><button id="formApply" class="primary"/></div></div>)";
        layer.SetInnerRML(html);
        if (kind == 2)
            ui.canvas("formPreview").paint = [this](kit::Canvas &c) { preview(c); };
        ui.text("formCancel", tr("Cancel", "取消"));
        ui.text("formApply", kind == 3 ? tr("Calculate", "计算总时长") : tr("Apply", "应用"));
        status(kind ? tr("Seconds per field: 0 to 600", "单项时长：0 至 600 秒") :
                      tr("Enter a name for this take.", "请输入片段名称。"));
        std::vector<Rml::Element *> choices;
        for (size_t i = 0; i < count; ++i)
        {
            auto &input = ui.input(field(i));
            choices.push_back(&input);
            if (kind)
            {
                auto &d = drafts.emplace_back(std::make_unique<kit::DecimalDraft>(input, 0., 600., "s"));
                if (batchDelay && (values[0] != values[1] || values[0] != values[2]))
                {
                    input.SetAttribute("placeholder", Rml::String(tr("Mixed", "混合值")));
                    d->begin(std::nullopt);
                    status(tr("Leave empty to keep individual delays.", "留空保留各片段原始延迟。"));
                }
                else
                    d->begin(values[i]);
            }
            else
            {
                if (auto *limit = ui.input("name").GetAttribute("maxlength"))
                    input.SetAttribute("maxlength", *limit);
                input.SetValue(name);
            }
        }
        choices.push_back(&ui.get("formCancel"));
        choices.push_back(&ui.get("formApply"));
        auto &trigger = ui.get("menu").IsVisible(true) ? ui.get("menu") : ui.get("demoView");
        dialog = std::make_unique<kit::Dialog>(trigger, layer, choices);
        for (auto *node : choices)
            dialog->keepOpen.push_back(node->GetId());
        router.open(*dialog);
    }
    bool action(const std::string &id)
    {
        if (!dialog || !dialog->open() || !dialog->contains(id))
            return false;
        if (id == "formCancel")
        {
            running = false;
            router.dismiss();
            return true;
        }
        if (running || host.composing())
            return true;
        if (mode == 0)
        {
            auto text = ui.input(field(0)).GetValue();
            if (text.find_first_not_of(" \t") == std::string::npos)
                fail(0, tr("Enter a name.", "名称不能为空。"));
            else
            {
                name = text;
                ui.input("name").SetValue(name);
                router.dismiss();
            }
            return true;
        }
        if (batchDelay)
        {
            if (drafts.front()->commit([this](double value) {
                    std::fill(delays.begin(), delays.end(), value);
                    return true;
                }))
                router.dismiss();
            else
                fail(0, tr("Enter 0 to 600 seconds.", "请输入 0 至 600 秒。"));
            return true;
        }
        if (mode == 3 && processed == drafts.size())
        {
            saved[mode] = checked;
            router.dismiss();
            return true;
        }
        checked.clear();
        for (size_t i = 0; i < drafts.size(); ++i)
            if (auto value = drafts[i]->read())
                checked.push_back(*value);
            else
            {
                fail(i, tr("Enter 0 to 600 seconds.", "请输入 0 至 600 秒。"));
                return true;
            }
        if (mode == 3)
        {
            total = 0;
            processed = 0;
            running = true;
            for (size_t i = 0; i < drafts.size(); ++i)
                ui.input(field(i)).SetDisabled(true);
            ui.get("formApply").SetAttribute("disabled", true);
            dialog->focus("formCancel");
            return true;
        }
        saved[mode] = checked;
        router.dismiss();
        return true;
    }
    void update()
    {
        if (!dialog || !dialog->open())
        {
            if (dialog)
                release();
            return;
        }
        auto *focus = host.context().GetFocusElement();
        if (focus && focused != focus->GetId() && dialog->contains(focus->GetId()))
        {
            focused = focus->GetId();
            Rml::ScrollIntoViewOptions options;
            options.vertical = Rml::ScrollAlignment::Nearest;
            focus->ScrollIntoView(options);
        }
        if (error && !host.composing())
        {
            bool valid = mode == 0 ? ui.input(field(*error)).GetValue().find_first_not_of(" \t") != std::string::npos :
                                     drafts[*error]->read().has_value() || (batchDelay && drafts.front()->mixed());
            if (valid)
            {
                ui.input(field(*error)).SetClass("invalid", false);
                status(batchDelay && drafts.front()->mixed() ?
                       tr("Leave empty to keep individual delays.", "留空保留各片段原始延迟。") : "");
                error.reset();
            }
        }
        if (!running)
            return;
        total += checked[processed++];
        status(std::format("{} {} / {}", tr("Checking", "正在核对"), processed, drafts.size()));
        if (processed == drafts.size())
        {
            running = false;
            ui.get("formApply").RemoveAttribute("disabled");
            ui.text("formApply", tr("Apply", "应用"));
            status(std::format("{}: {:.6g} s", tr("Total", "总时长"), total));
            dialog->focus("formApply");
        }
    }
};

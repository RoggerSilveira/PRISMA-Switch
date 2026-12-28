//
//  helper.cpp
//  Moonlight
//
//  Created by Даниил Виноградов on 29.05.2021.
//

#include "helper.hpp"
#include "prisma_aviso.hpp"

#include <utility>

using namespace brls;

void showAlert(std::string message, const std::function<void(void)>& cb) {
    prisma::avisoSimples("Aviso", message, cb);
}

void showError(const std::string& message, const std::function<void(void)>& cb) {
    prisma::avisoSimples("Algo deu errado", message, cb);
}

brls::Dialog* createLoadingDialog(
    const std::string& text, const std::function<void(void)>& onCancel) {
    Style style = Application::getStyle();
    Box* holder = new Box(Axis::COLUMN);

    auto* label = new Label();
    label->setId("loading_text");
    label->setText(text);
    label->setFontSize(style["brls/dialog/fontSize"]);
    label->setHorizontalAlign(HorizontalAlign::CENTER);
    label->setMarginBottom(21);

    auto* spinner = new ProgressSpinner(ProgressSpinnerSize::LARGE);
    spinner->View::setSize(Size(92, 92));

    holder->addView(label);
    holder->addView(spinner);

    holder->setAlignItems(AlignItems::CENTER);
    holder->setJustifyContent(JustifyContent::CENTER);
    holder->setPadding(style["brls/dialog/paddingTopBottom"],
                       style["brls/dialog/paddingLeftRight"], 28,
                       style["brls/dialog/paddingLeftRight"]);

    auto* dialog = new Dialog(holder);
    if (onCancel) {
        dialog->addButton("common/cancel"_i18n, [onCancel] { onCancel(); });
    }
    dialog->setCancelable(false);
    dialog->setFocusable(!onCancel);
    dialog->setHideHighlight(!onCancel);
    return dialog;
}

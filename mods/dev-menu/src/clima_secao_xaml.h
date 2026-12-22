// clima_secao_xaml.h - abre e fecha seções na página do mod (1.21.1; várias seções desde a 1.22.0). Só texto, sem acesso ao jogo:
// testado em tests/secao_teste.cpp com a página que o platform gerou.
//
// O platform escreve a página (A_ModPage_01.xaml) toda vez que ela é aberta, antes de o jogo ler. Aqui a página recebe:
//   - um cabeçalho com visual próprio (ABRIR / FECHAR) e a linha inteira clicável, no lugar do seletor Ligado/Desligado;
//   - um elemento sem tamanho que aparece só com a seção aberta (mesma construção de A_PCVideoOptions.xaml, do jogo);
//   - a visibilidade das linhas da seção presa a esse elemento. O estilo de linha do jogo (A_Style_ListBoxItem_List_Default)
//     já recolhe a linha inteira quando o conteúdo dela está recolhido.
// Nenhuma linha é criada, removida ou trocada de lugar: o platform conta as linhas pela posição.
#pragma once
#include <string>
#include <vector>

namespace clima_secao {

// A seção n usa os nomes DevMenuCab<n> (cabeçalho), DevMenuSecao<n> (elemento sem tamanho) e DevMenu_Secao<n> (estilo).
inline constexpr char kHeaderName[] = "DevMenuCab";

struct Section { std::string header, last; int rows; };   // rótulos (Latin-1) do cabeçalho e da última linha; linhas depois do cabeçalho

// `header_name`: o nome do cabeçalho na página. É DevMenuCab<n>, menos quando o platform já deu nome à linha: na página
// "Todas as configurações" a primeira linha se chama FirstItem, e o jogo procura esse nome para pôr o foco.
inline std::string section_style(int n, const std::string& header_name) {
    const std::string i = std::to_string(n);
    return "            <Style x:Key=\"DevMenu_Secao" + i + "\" TargetType=\"Grid\">\n"
           "                <Setter Property=\"Visibility\" Value=\"Collapsed\" />\n"
           "                <Style.Triggers>\n"
           "                    <DataTrigger Binding=\"{Binding SelectedIndex, ElementName=" + header_name + "}\" Value=\"1\">\n"
           "                        <Setter Property=\"Visibility\" Value=\"Visible\" />\n"
           "                    </DataTrigger>\n"
           "                </Style.Triggers>\n"
           "            </Style>\n";
}
inline std::string section_grid(int n) {
    const std::string i = std::to_string(n);
    return "<Grid x:Name=\"DevMenuSecao" + i + "\" Width=\"0\" Height=\"0\" Style=\"{StaticResource DevMenu_Secao" + i + "}\" />\r\n";
}

inline constexpr char kResources[] = R"X(            <Style x:Key="DevMenu_SecaoBotao" TargetType="local:FZButton">
                <Setter Property="Width" Value="764" />
                <Setter Property="Height" Value="46" />
                <Setter Property="MinWidth" Value="1" />
                <Setter Property="MinHeight" Value="1" />
                <Setter Property="VerticalAlignment" Value="Center" />
                <Setter Property="HorizontalAlignment" Value="Left" />
                <Setter Property="IsSfxEnabled" Value="False" />
                <Setter Property="Focusable" Value="False" />
                <Setter Property="Template">
                    <Setter.Value>
                        <ControlTemplate TargetType="{x:Type local:FZButton}">
                            <Border Background="Transparent" />
                        </ControlTemplate>
                    </Setter.Value>
                </Setter>
            </Style>
            <Style x:Key="DevMenu_SecaoCabecalho" TargetType="local:SpinnerControl">
                <Setter Property="Template">
                    <Setter.Value>
                        <ControlTemplate TargetType="local:SpinnerControl">
                            <Grid VerticalAlignment="Center">
                                <Grid VerticalAlignment="Center">
                                    <Grid.ColumnDefinitions>
                                        <ColumnDefinition Width="*"/>
                                        <ColumnDefinition Width="375"/>
                                    </Grid.ColumnDefinitions>
                                    <local:FZTextBlock Text="{TemplateBinding Label}" Style="{StaticResource A_Style_FZTextBlock_SpinnerTitle}" HorizontalAlignment="Left" />
                                    <Grid Grid.Column="1" Margin="0,0,-15,0">
                                        <local:FZTextBlock x:Name="TextoAbrir" Text="ABRIR" Style="{StaticResource A_Style_FZTextBlock_SpinnerItem}" HorizontalAlignment="Center" />
                                        <local:FZTextBlock x:Name="TextoFechar" Text="FECHAR" Style="{StaticResource A_Style_FZTextBlock_SpinnerItem}" HorizontalAlignment="Center" Visibility="Hidden" />
                                        <Grid HorizontalAlignment="Right" VerticalAlignment="Center" Margin="0,0,12,0">
                                            <ContentControl x:Name="SetaAbrir" Style="{StaticResource A_Style_Arrow_Down}" Focusable="False" />
                                            <ContentControl x:Name="SetaFechar" Style="{StaticResource A_Style_Arrow_Up}" Focusable="False" Visibility="Hidden" />
                                        </Grid>
                                    </Grid>
                                </Grid>
                                <local:FZButton x:Name="BotaoAbrir" Command="{TemplateBinding NextSelectCommand}" Style="{StaticResource DevMenu_SecaoBotao}" />
                                <local:FZButton x:Name="BotaoFechar" Command="{TemplateBinding PrevSelectCommand}" Style="{StaticResource DevMenu_SecaoBotao}" Visibility="Collapsed" />
                            </Grid>
                            <ControlTemplate.Triggers>
                                <DataTrigger Binding="{Binding SelectedIndex, RelativeSource={RelativeSource Self}}" Value="1">
                                    <Setter TargetName="TextoAbrir" Property="Visibility" Value="Hidden" />
                                    <Setter TargetName="TextoFechar" Property="Visibility" Value="Visible" />
                                    <Setter TargetName="SetaAbrir" Property="Visibility" Value="Hidden" />
                                    <Setter TargetName="SetaFechar" Property="Visibility" Value="Visible" />
                                    <Setter TargetName="BotaoAbrir" Property="Visibility" Value="Collapsed" />
                                    <Setter TargetName="BotaoFechar" Property="Visibility" Value="Visible" />
                                </DataTrigger>
                            </ControlTemplate.Triggers>
                        </ControlTemplate>
                    </Setter.Value>
                </Setter>
            </Style>
)X";

enum class Result { patched, already, no_section, unexpected };

inline bool replace_once(std::string& s, const std::string& from, const std::string& to) {
    const size_t p = s.find(from);
    if (p == std::string::npos || s.find(from, p + 1) != std::string::npos) return false;
    s.replace(p, from.size(), to);
    return true;
}

// Uma seção: só as linhas dela.
inline Result patch_rows(std::string& page, const Section& sec, int number, std::string& name) {
    const std::string &header = sec.header, &last = sec.last, num = std::to_string(number);
    const int rows = sec.rows;
    const std::string kEnd = "/>", kList = "<local:CommonListBox", kListEnd = "</local:CommonListBox>";
    const std::string head_tag = "<local:SpinnerControl Label=\"" + header + "\"";
    const size_t h = page.find(head_tag);
    if (h == std::string::npos) return Result::no_section;
    if (page.find(head_tag, h + 1) != std::string::npos) return Result::unexpected;
    const size_t list = page.rfind(kList, h), list_end = page.find(kListEnd, h);
    if (list == std::string::npos || list_end == std::string::npos ||
        (page.rfind(kListEnd, h) != std::string::npos && page.rfind(kListEnd, h) > list))
        return Result::unexpected;

    // as linhas, uma a uma, sem nada além de espaço entre elas
    const auto element = [&](size_t at, std::string& out, bool named = false) -> size_t {   // devolve onde termina
        const size_t e = page.find(kEnd, at);
        if (e == std::string::npos || e > list_end) return std::string::npos;
        out = page.substr(at, e + kEnd.size() - at);
        return out.find('<', 1) == std::string::npos && (named || out.find("x:Name=") == std::string::npos) ? e + kEnd.size() : std::string::npos;
    };
    std::string head;
    size_t at = element(h, head, true);
    if (at == std::string::npos) return Result::unexpected;
    const std::string kName = " x:Name=\"";
    const size_t has = head.find(kName);
    if (has == std::string::npos) {
        name = kHeaderName + num;
    } else {
        const size_t from = has + kName.size();
        name = head.substr(from, head.find('"', from) - from);
        if (name != "FirstItem") return Result::unexpected;
    }
    if (!replace_once(head, "Style=\"{StaticResource A_Style_SpinnerControl_Default}\"",
                      "Style=\"{StaticResource DevMenu_SecaoCabecalho}\"" + (has == std::string::npos ? kName + name + "\"" : std::string())))
        return Result::unexpected;
    std::string body;
    for (int i = 0; i < rows; ++i) {
        const size_t n = page.find_first_not_of(" \t\r\n", at);
        if (n == std::string::npos || (page.compare(n, 22, "<local:SpinnerControl ") != 0 && page.compare(n, 8, "<Slider ") != 0))
            return Result::unexpected;
        std::string row;
        const size_t e = element(n, row);
        if (e == std::string::npos || row.find("Visibility=") != std::string::npos) return Result::unexpected;
        // 1.24.2: linhas <Slider> (ajustes e escolhas) não têm Label: o nome está no Heading do item do Tag.
        // Até a 1.24.1, uma seção terminada em ajuste ou escolha fazia a página toda ficar sem seções.
        bool is_last = row.find("Label=\"" + last + "\"") != std::string::npos;
        if (!is_last && page.compare(n, 8, "<Slider ") == 0) {
            const std::string kTag = "Tag=\"{StaticResource ";
            const size_t t = row.find(kTag);
            if (t == std::string::npos) return Result::unexpected;
            const size_t k = t + kTag.size(), ke = row.find('}', k);
            if (ke == std::string::npos) return Result::unexpected;
            const std::string item = "x:Key=\"" + row.substr(k, ke - k) + "\" Heading=\"" + last + "\"";
            is_last = page.find(item) != std::string::npos;
        }
        if (is_last != (i == rows - 1)) return Result::unexpected;
        body += page.substr(at, n - at);
        body += row.substr(0, row.size() - kEnd.size()) + "Visibility=\"{Binding Visibility, ElementName=DevMenuSecao" + num + "}\" />";
        at = e;
    }

    std::string out;
    out.reserve(page.size() + 4096);
    out.append(page, 0, list);
    out += section_grid(number);
    out.append(page, list, h - list);
    out += head;
    out += body;
    out.append(page, at, std::string::npos);
    page.swap(out);
    return Result::patched;
}

// Todas as seções ou nenhuma: se qualquer coisa não for exatamente a esperada, `page` fica como estava.
// `names` recebe o nome de cada cabeçalho na página.
inline Result patch(std::string& page, const std::vector<Section>& sections, std::vector<std::string>* names = nullptr) {
    if (page.find("x:Key=\"DevMenu_Secao0\"") != std::string::npos) return Result::already;
    if (sections.empty() || page.find("<local:SpinnerControl Label=\"" + sections[0].header + "\"") == std::string::npos) return Result::no_section;
    std::string work = page, styles = kResources;
    std::vector<std::string> found(sections.size());
    for (size_t i = 0; i < sections.size(); ++i) {
        if (patch_rows(work, sections[i], int(i), found[i]) != Result::patched) return Result::unexpected;
        styles += section_style(int(i), found[i]);
    }
    const size_t res = work.find("</Page.Resources>");
    const size_t dict = res == std::string::npos ? res : work.rfind("</ResourceDictionary>", res);
    if (dict == std::string::npos) return Result::unexpected;
    const size_t line = work.rfind('\n', dict) + 1;   // início da linha do </ResourceDictionary>
    if (work.find_first_not_of(" \t", line) != dict) return Result::unexpected;
    work.insert(line, styles);
    page.swap(work);
    if (names) *names = found;
    return Result::patched;
}

// Títulos das páginas (de qualquer mod): o platform só passa a-z para maiúsculas, e "Avançado" virava "AVANçADO".
// Troca só letras acentuadas (Latin-1, um byte cada) nos títulos que já estão em maiúsculas. Devolve quantas trocou.
inline int upper_titles(std::string& page) {
    const std::string kContent = " Content=\"";
    int changed = 0;
    for (size_t p = 0; (p = page.find(kContent, p)) != std::string::npos;) {
        const size_t from = p + kContent.size(), to = page.find('"', from), end = page.find("/>", from);
        p = from;
        if (to == std::string::npos || end == std::string::npos || to > end) continue;
        if (page.substr(to, end - to).find("{StaticResource A_Style_ContentControl_ScreenTitleBlock}") == std::string::npos) continue;
        bool title = true;
        for (size_t i = from; i < to; ++i) if ((page[i] >= 'a' && page[i] <= 'z') || page[i] == '{' || page[i] == '<') title = false;
        if (!title) continue;
        for (size_t i = from; i < to; ++i) {
            const unsigned char c = static_cast<unsigned char>(page[i]);
            if (c >= 0xE0 && c <= 0xFE && c != 0xF7) { page[i] = static_cast<char>(c - 0x20); ++changed; }
        }
    }
    return changed;
}

}  // namespace clima_secao

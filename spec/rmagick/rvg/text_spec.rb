# frozen_string_literal: true

describe Magick::RVG, '#text' do
  # The quoted operand of every `text` primitive in the MVG the canvas builds.
  def text_tokens(text, **styles)
    rvg = described_class.new(300, 60) do |canvas|
      element = canvas.text(10, 30, text)
      element.styles(**styles) unless styles.empty?
    end
    text_primitives(rvg).map { |line| line.chomp.split(' ', 3).last }
  end

  def text_primitives(rvg)
    gc = Magick::RVG::Utility::GraphicContext.new
    rvg.add_outermost_primitives(gc)
    gc.inspect.lines.grep(/\Atext /)
  end

  def last_position(rvg)
    text_primitives(rvg).last.split[1]
  end

  # The x (axis 0) or y (axis 1) of every `text` primitive of "aaa" and the tspan "a" after it.
  def coordinates(anchor, styles, axis)
    rvg = described_class.new(300, 200) do |canvas|
      canvas.text(100, 100, 'aaa').styles(text_anchor: anchor, **styles).tspan('a').styles(text_anchor: 'start')
    end
    text_primitives(rvg).map { |line| Float(line.split[1].split(',')[axis]) }
  end

  def strategy(text: '', font_size: 12)
    gc = Magick::RVG::Utility::GraphicContext.new
    gc.font_size(font_size)
    Magick::RVG::Utility::LRTextStrategy.new(gc, text)
  end

  # The same operand, quoted by Magick::Draw#text alone.
  def draw_token(text)
    draw = Magick::Draw.new
    draw.text(10, 30, text)
    draw.inspect.split(' ', 3).last
  end

  # Regression: TextStrategy#enquote wrapped the text in quotes before handing it
  # to Magick::Draw#text, which quotes it itself. Draw#text does not trust a
  # string that merely looks quoted -- it cannot, because that is how text ending
  # in a backslash used to break out of the MVG token -- so the quotes enquote had
  # added were drawn as part of the text.
  it 'quotes the text exactly once' do
    ['plain text', "a'b", 'a"b', "a'b\"c", 'a{b}c', 'C:\\path', 'trailing backslash\\', "a'b\"c\\}"].each do |text|
      expect(text_tokens(text)).to eq([draw_token(text)])
    end
  end

  it 'draws text that has invalid bytes' do
    [{}, { letter_spacing: 1 }, { writing_mode: 'tb' }].each do |styles|
      rvg = described_class.new(40, 40) { |canvas| canvas.text(10, 30, "caf\xE9 b").styles(styles) }

      expect { rvg.draw }.not_to raise_error
    end
  end

  it 'draws the text after empty strings' do
    rvg = described_class.new(300, 60) do |canvas|
      canvas.text(10, 30, '') do |text|
        text.tspan('')
        text.tspan('one')
      end
    end

    expect(text_primitives(rvg)).to eq(["text 10,30 'one'\n"])
  end

  # Regression: The spaces at the end were lost, and a space at the start was counted twice with some orientations.
  it 'counts the spaces at the start and the end of the text' do
    texts = ['a ', 'a  ', ' ']
    [
      { letter_spacing: 1 },
      { word_spacing: 3 },
      { writing_mode: 'tb' },
      { writing_mode: 'tb', glyph_orientation_vertical: 0, word_spacing: 3 },
      { glyph_orientation_horizontal: 90 },
      { glyph_orientation_horizontal: 270, word_spacing: 3 }
    ].each do |styles|
      texts.each do |text|
        one_text = described_class.new(300, 60) { |canvas| canvas.text(10, 30, "#{text}a").styles(styles) }
        two_texts = described_class.new(300, 60) { |canvas| canvas.text(10, 30, text).styles(styles).tspan('a') }

        one, two = [one_text, two_texts].map { |rvg| last_position(rvg).split(',').map { |value| Float(value) } }

        # The font can have kerning for the space.
        expect(two).to match(one.map { |value| a_value_within(1).of(value) })
      end
    end
  end

  # Regression: The next text was drawn as if text_anchor had not moved the text.
  it 'moves the text and the next text for text_anchor' do
    {
      { letter_spacing: 1 } => 0,
      { glyph_orientation_horizontal: 90, font_size: 8 } => 0,
      { glyph_orientation_horizontal: 180 } => 0,
      { writing_mode: 'tb' } => 1
    }.each do |styles, axis|
      start = coordinates('start', styles, axis)
      length = start.last - start.first

      expect(coordinates('middle', styles, axis)).to match(start.map { |value| a_value_within(0.01).of(value - (length / 2)) })
      expect(coordinates('end', styles, axis)).to match(start.map { |value| a_value_within(0.01).of(value - length) })
    end
  end

  it 'draws the next text at the end of the text without a style that places each glyph' do
    text_x, start = coordinates('start', {}, 0)

    expect(coordinates('middle', {}, 0)).to match([text_x, a_value_within(0.01).of((text_x + start) / 2)])
    expect(coordinates('end', {}, 0)).to eq([text_x, text_x])
  end

  it 'draws the text with an unknown text_anchor as with start' do
    unknown, start = %w[unknown start].map do |anchor|
      text_primitives(described_class.new(300, 60) { |canvas| canvas.text(10, 30, 'one').styles(text_anchor: anchor).tspan('two') })
    end

    expect(unknown).to eq(start)
  end

  # Regression: A percentage moved the text down with any sign, and the width of the first glyph changed the distance.
  it 'moves the text for baseline_shift' do
    position = lambda do |text, styles|
      rvg = described_class.new(300, 200) { |canvas| canvas.text(100, 100, text).styles(font_size: 20, **styles) }
      text_primitives(rvg).first.split[1].split(',').map { |value| Float(value) }
    end
    draw = Magick::Draw.new
    draw.pointsize = 20
    metrics = draw.get_type_metrics('a')
    line_height = metrics.ascent - metrics.descent
    distances = [
      ['super', line_height / 2],
      ['sub', -line_height / 2],
      ['50%', line_height / 2],
      ['-25%', -line_height / 4],
      ['12.5%', line_height / 8],
      [:"50%", line_height / 2],
      ['x50%', 0],
      ['50%x', 0],
      [5, 5],
      [-5, -5]
    ]

    %w[i W].product(distances).each do |text, (shift, distance)|
      x, y = position.call(text, {})
      expect(position.call(text, { baseline_shift: shift })).to match([x, a_value_within(0.01).of(y - distance)])

      x, y = position.call(text, { writing_mode: 'tb' })
      expect(position.call(text, { writing_mode: 'tb', baseline_shift: shift })).to match([a_value_within(0.01).of(x + distance), y])
    end
  end

  # Regression: The part of the glyphs below the baseline was not counted.
  it 'centers vertical text on x and starts it at y' do
    draw = Magick::Draw.new
    draw.pointsize = 20
    metrics = draw.get_type_metrics('a')
    line_height = (metrics.ascent - metrics.descent).round
    line_center = (metrics.ascent + metrics.descent) / 2
    strategy = strategy(text: 'To', font_size: 20)
    t, o = %w[T o].map { |glyph| strategy.text_width(glyph) }

    [0, 3].product([0, 90, 180, 270]).each do |spacing, angle|
      rvg = described_class.new(300, 200) do |canvas|
        canvas.text(100, 100, 'To').styles(writing_mode: 'tb', glyph_orientation_vertical: angle, font_size: 20, letter_spacing: spacing)
      end
      expected = {
        0 => [-t / 2, metrics.ascent, -o / 2, metrics.ascent + line_height + spacing],
        90 => [-line_center, 0, -line_center, t + strategy.kerning('T', 'o') + spacing],
        180 => [t / 2, -metrics.descent, o / 2, -metrics.descent + line_height + spacing],
        270 => [line_center, t, line_center, t + spacing + o]
      }[angle]

      actual = text_primitives(rvg).flat_map { |line| line.split[1].split(',').map { |value| Float(value) - 100 } }
      expect(actual).to match(expected.map { |value| a_value_within(0.01).of(value) })
    end
  end

  # Regression: The glyphs did not have the kerning of their neighbors, and the rounding errors added up.
  it 'places the glyphs as ImageMagick does, apart from letter_spacing' do
    text = 'To AVWWW." ' * 4
    draw = Magick::Draw.new

    [12.5, 50].product([[{}, 0], [{ writing_mode: 'tb' }, 1]]).each do |font_size, (styles, axis)|
      draw.pointsize = font_size
      expected = text.each_char.with_index.filter_map do |glyph, index|
        spacing = text[0...index].delete(' ').size * 2
        draw.get_type_metrics(text[0..index]).width - draw.get_type_metrics(glyph).width + spacing unless glyph == ' '
      end

      rvg = described_class.new(300, 300) { |canvas| canvas.text(0, 0, text).styles(font_size: font_size, letter_spacing: 2, **styles) }
      actual = text_primitives(rvg).map { |line| Float(line.split[1].split(',')[axis]) }
      expect(actual).to match(expected.map { |value| a_value_within(3).of(value) })
    end
  end

  # Regression: An accent in a separate character was drawn as the next glyph.
  it 'draws an accent with its letter' do
    [{ letter_spacing: 1 }, { glyph_orientation_horizontal: 90 }, { writing_mode: 'tb' }].each do |styles|
      expect(text_tokens("e\u0301a", **styles)).to eq([draw_token("e\u0301"), draw_token('a')])
    end
    expect(strategy.split_glyphs("e\u0301a\xFF\u3042\xE3\x81")).to eq(["e\u0301", 'a', "\xFF", "\u3042", "\xE3", "\x81"])
  end

  # ImageMagick takes all the text for Latin-1 if it has an invalid byte, and has other widths then.
  it 'does not use the kerning of text that is not valid UTF-8' do
    strategy = self.strategy
    allow(strategy).to receive(:text_width).and_return(1)

    expect(strategy.kern([2, 2], "\u3042\u3044")).to eq([1, 2])
    ["\u3042\xE3\x81", "\xE9\u3042", "\u3042".b, "\u3042\u3044".encode('Shift_JIS')].each do |text|
      expect(strategy.split_glyphs(text).join).to eq(text)
      expect(strategy.kern([2, 2, 2], text)).to eq([2, 2, 2])
    end
  end

  it 'does not count the part of a glyph that sticks out' do
    strategy = self.strategy
    allow(strategy).to receive(:measure) { |text| (text.length * 10) + (text.end_with?('T') ? 5 : 0) }

    expect(strategy.text_rel_coords('Ta').first).to eq([10, 10])
  end

  it 'does not take the circle that stands for a missing letter for kerning' do
    strategy = self.strategy
    allow(strategy).to receive(:text_width) { |text| text == "\u0301" ? 12 : 3 }

    expect(strategy.kerning(' ', "\u0301")).to eq(0)
  end

  it 'measures punctuation as in text that has letters' do
    [['1.2', ''], ["\u00b5 1.2m", 'a|'], ["A\u3042 1.2", "\u3042|"]].each do |text, prefix|
      strategy = strategy(text: text)
      allow(strategy).to receive(:measure).and_return(1)
      strategy.text_width('.')
      strategy.text_width('A')

      expect(strategy).to have_received(:measure).with("#{prefix}.|")
      expect(strategy).to have_received(:measure).with('A|')
    end
  end

  # Noto Serif CJK has wider digits after Latin letters.
  it 'measures digits as they are after the letter before them' do
    text = "1A1\u304211"
    strategy = strategy(text: text)
    allow(strategy).to receive(:measure) do |measured|
      (measured.count("aA\u3042") * 10) + (measured.count('1') * 4) + measured.scan(/[aA][1|]*/).join.count('1')
    end

    expect(strategy.kern(strategy.text_rel_coords(text).first, text)).to eq([5, 10, 5, 10, 4, 4])
  end

  # Regression: Rotated glyphs were off x by the part below the baseline, and off y by it or by the widest glyph.
  it 'starts horizontal text at x and puts the box of each rotated glyph on y' do
    positions = lambda do |angle|
      rvg = described_class.new(300, 200) do |canvas|
        canvas.text(100, 100, 'To W').styles(glyph_orientation_horizontal: angle, font_size: 20, letter_spacing: 3)
      end
      text_primitives(rvg).flat_map { |line| line.split[1].split(',').map { |value| Float(value) - 100 } }
    end
    draw = Magick::Draw.new
    draw.pointsize = 20
    metrics = draw.get_type_metrics('a')
    strategy = strategy(text: 'To W', font_size: 20)
    t, o, space, w = 'To W'.chars.map { |glyph| strategy.text_width(glyph) }
    line_height = (metrics.ascent - metrics.descent).round

    {
      90 => [-metrics.descent, -t, -metrics.descent + line_height + 3, -o, -metrics.descent + (line_height * 3) + 6, -w],
      180 => [t, -metrics.ascent, t + 3 + o, -metrics.ascent, t + o + space + 6 + w, -metrics.ascent],
      270 => [metrics.ascent, 0, metrics.ascent + line_height + 3, 0, metrics.ascent + (line_height * 3) + 6, 0]
    }.each do |angle, expected|
      expect(positions.call(angle)).to match(expected.map { |value| a_value_within(0.01).of(value) })
    end
  end

  # Regression: Vertical text raised TypeError.
  it 'rounds the glyph orientation to the closest multiple of 90' do
    primitives = lambda do |styles|
      gc = Magick::RVG::Utility::GraphicContext.new
      described_class.new(300, 200) { |canvas| canvas.text(100, 100, 'ab').styles(**styles) }.add_outermost_primitives(gc)
      gc.inspect.lines.grep(/\A(text|rotate) /)
    end

    [[44, 0], [45, 90], [89.5, 90], [135, 180], [225, 270], [314, 270], [315, 0], [405, 90], [-45, 0]].each do |angle, rounded|
      expect(primitives.call(glyph_orientation_horizontal: angle)).to eq(primitives.call(glyph_orientation_horizontal: rounded))
      expect(primitives.call(writing_mode: 'tb', glyph_orientation_vertical: angle))
        .to eq(primitives.call(writing_mode: 'tb', glyph_orientation_vertical: rounded))
    end
  end

  # Regression: 'rl-tb' raised NoMethodError.
  it 'does not support right-to-left text' do
    %w[rl rl-tb].each do |mode|
      rvg = described_class.new(300, 60) { |canvas| canvas.text(10, 30, 'one').styles(writing_mode: mode) }
      expect { rvg.draw }.to raise_error(NotImplementedError)
    end
  end

  it 'splits the text at WORD_SEP' do
    [
      [/ /, 'a b', %w[a b]],
      [/ /, 'a  ', ['a', '', '']],
      [/ +/, 'a  ', ['a', '']],
      [//, 'ab', %w[a b]],
      [//, 'a ', ['a', ' ']],
      [/(\b)/, 'ab', ['ab']],
      [/(?<=\d)/, '12', %w[1 2]],
      [/ */, 'a ', ['a', '']],
      [/ /, "\xE9 b ", ["\xE9", 'b', '']],
      [//, "\u3042b\xE9", ["\u3042", "b\xE9"]],
      [/\W/, "caf\xE9 b", ["caf\xE9", 'b']]
    ].each do |separator, text, words|
      stub_const('Magick::RVG::WORD_SEP', separator)
      strategy = Magick::RVG::Utility::LRTextStrategy.new(Magick::RVG::Utility::GraphicContext.new)

      expect(strategy.split_words(text)).to eq(words)
    end
  end

  it 'quotes vertical text exactly once' do
    expect(text_tokens("x\\", writing_mode: 'tb')).to eq([draw_token('x'), draw_token("\\")])
  end

  # Regression: Each drawing started where the previous one had ended.
  it 'draws the text in the same place each time' do
    rvg = described_class.new(300, 60) do |canvas|
      canvas.text(10, 30, 'one') do |text|
        text.tspan('two').d(0, 5)
        text.tspan('three')
      end
    end

    first = text_primitives(rvg)
    one, two, three = first.map { |line| line.split[1].split(',').map { |value| Float(value) } }

    expect(one).to eq([10, 30])
    expect(two).to match([a_value > one[0], 35])
    expect(three).to match([a_value > two[0], 35])
    expect(text_primitives(rvg)).to eq(first)
  end

  # Regression: `d` had no effect on an element that has no string of its own.
  it 'moves the text position by d without a string' do
    rvg = described_class.new(300, 60) do |canvas|
      canvas.text(10, 30).d(20, 5).tspan('one')
      canvas.text(10, 30).tref(Magick::RVG::Tspan.new('two')).d(20, 5)
      canvas.text(10, 30) do |text|
        text.tspan(nil).d(20, 5)
        text.tspan('three')
      end
    end

    expect(text_primitives(rvg)).to eq(["text 30,35 'one'\n", "text 30,35 'two'\n", "text 30,35 'three'\n"])
  end

  # Regression: The block was ignored.
  it 'yields the new tspan to the block of tspan' do
    yielded = []
    one = Magick::RVG::Text.new.tspan('one') { |tspan| yielded << tspan }
    two = one.tspan('two') { |tspan| yielded << tspan }

    expect(yielded).to match([equal(one), equal(two)])
  end

  it 'refers to a frozen Tspan with tref' do
    tspan = Magick::RVG::Tspan.new('abc').freeze
    rvg = described_class.new(60, 30) { |canvas| canvas.text(5, 20) { |text| text.tref(tspan) } }

    expect(text_primitives(rvg)).to eq(["text 5,20 'abc'\n"])
  end

  it 'rotates the text about the position that d gives' do
    [
      ->(canvas) { canvas.text(10, 30, 'one').d(20, 5).rotate(90) },
      ->(canvas) { canvas.text(10, 30).tref(Magick::RVG::Tspan.new('one')).d(20, 5).rotate(90) }
    ].each do |draw|
      gc = Magick::RVG::Utility::GraphicContext.new
      described_class.new(300, 60, &draw).add_outermost_primitives(gc)

      expect(gc.inspect).to match(/^translate 30,35\nrotate 90\ntranslate -30,-35\n(.*\n)*text 30,35 'one'$/)
    end
  end

  it 'draws the text of a pattern in the same place for each shape' do
    pattern = Magick::RVG::Pattern.new(40, 40) { |canvas| canvas.text(2, 30, 'one') }
    rvg = described_class.new(100, 50) do |canvas|
      canvas.rect(40, 40).styles(fill: pattern)
      canvas.rect(40, 40, 50, 0).styles(fill: pattern)
    end

    first, second = text_primitives(rvg)

    expect(first).to start_with('text 2,30 ')
    expect(second).to eq(first)
  end
end

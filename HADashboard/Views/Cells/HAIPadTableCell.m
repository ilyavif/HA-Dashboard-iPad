#import "HAIPadTableCell.h"
#import "HAIPadTableConfig.h"
#import "HADashboardConfig.h"
#import "HAIconMapper.h"
#import "HATheme.h"
#import "HAEntity.h"

static CGFloat HAIPadTableClampedSize(NSDictionary *a, NSString *key, CGFloat low, CGFloat high) {
    return MAX(low, MIN(high, [a[key] doubleValue]));
}
static BOOL HasSecondary(NSDictionary *row) {
    for (NSDictionary *cell in row[@"cells"]) if ([cell[@"secondary"] count]) return YES;
    return NO;
}
static CGFloat RowHeight(NSDictionary *row, NSDictionary *a) {
    CGFloat value = HAIPadTableClampedSize(a, @"value_font_size", 12, 48);
    CGFloat cost = [a[@"cost_font_size"] doubleValue] > 0 ? HAIPadTableClampedSize(a, @"cost_font_size", 9, 40) : value * .75;
    CGFloat padding = HAIPadTableClampedSize(a, @"row_padding", 8, 24);
    return MAX(HAIPadTableClampedSize(a, @"icon_size", 16, 48) + 10, value + (HasSecondary(row) ? MAX(18, cost) : 0) + padding);
}
static UIColor *Color(NSString *value, UIColor *fallback) {
    return value.length ? ([HATheme colorFromStringOrNil:value] ?: fallback) : fallback;
}

#import "HAIPadPanelView.inc"
#import "HAIPadVacuumView.inc"

@interface HAIPadTableCell ()
@property (nonatomic, strong) HAIPadPanelView *panelView;
@property (nonatomic, strong) HAIPadVacuumView *vacuumView;
@property (nonatomic, copy) NSDictionary *table;
@property (nonatomic, copy) NSDictionary *entities;
@property (nonatomic, assign) BOOL needsRebuild;
@property (nonatomic, assign) CGSize previousSize;
@end
@implementation HAIPadTableCell
+ (CGFloat)preferredHeightForSection:(HADashboardConfigSection *)section width:(CGFloat)width {
    NSDictionary *t = section.customProperties[@"ipadTable"];
    if ([t[@"vacuum_page"] boolValue]) return 320; // Panel layout fills the actual viewport.
    if ([t[@"panel"] boolValue]) return [HAIPadPanelView height:t];
    CGFloat h = 44 + ([t[@"title"] length] ? 28 : 0);
    for (NSDictionary *row in t[@"rows"]) h += RowHeight(row, t[@"appearance"]);
    return MAX(72, h);
}
- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.contentView.backgroundColor = [HATheme cellBackgroundColor];
        self.contentView.layer.cornerRadius = 12;
        self.contentView.clipsToBounds = YES;
    }
    return self;
}
- (void)prepareForReuse {
    [super prepareForReuse];
    [self.vacuumView setPageVisible:NO];self.vacuumView=nil;
    self.panelView = nil;
    self.table = nil;
    self.entities = nil;
    self.needsRebuild = YES;
    for (UIView *v in self.contentView.subviews) [v removeFromSuperview];
}
- (void)configureWithSection:(HADashboardConfigSection *)section entities:(NSDictionary<NSString *,HAEntity *> *)entities {
    self.table = section.customProperties[@"ipadTable"];
    self.entities = entities;
    self.contentView.layer.cornerRadius=PSize(self.table[@"appearance"],@"corner_radius",[HATheme ipadSize:@"card_radius" fallback:12 min:0 max:36],0,36);
    self.contentView.backgroundColor = Color(self.table[@"appearance"][@"background_color"], [HATheme cellBackgroundColor]);
    if(self.table[@"appearance"][@"opacity"])self.contentView.backgroundColor=[self.contentView.backgroundColor colorWithAlphaComponent:PSize(self.table[@"appearance"],@"opacity",1,0,1)];
    self.needsRebuild = YES;
    [self setNeedsLayout];
}
- (UILabel *)label:(NSString *)text frame:(CGRect)frame size:(CGFloat)size color:(UIColor *)color align:(NSTextAlignment)align {
    UILabel *label = [[UILabel alloc] initWithFrame:frame];
    label.text = text;
    label.textColor = color;
    label.font = [UIFont systemFontOfSize:size weight:UIFontWeightSemibold];
    label.textAlignment = align;
    label.adjustsFontSizeToFitWidth = YES;
    label.minimumScaleFactor = .45;
    label.numberOfLines = 1;
    label.lineBreakMode = NSLineBreakByClipping;
    [self.contentView addSubview:label];
    return label;
}
- (void)line:(CGRect)frame {
    UIView *v = [[UIView alloc] initWithFrame:frame];
    v.backgroundColor = [[HATheme primaryTextColor] colorWithAlphaComponent:.15];
    v.userInteractionEnabled = NO;
    [self.contentView addSubview:v];
}
- (void)value:(NSDictionary *)spec frame:(CGRect)frame size:(CGFloat)size unitSize:(CGFloat)unitSize appearance:(NSDictionary *)a {
    NSString *number = [HAIPadTableConfig textForSpec:spec entities:self.entities decimals:[a[@"decimals"] integerValue]];
    NSString *unit = [number isEqualToString:@"—"] ? @"" : [HAIPadTableConfig unitForSpec:spec entities:self.entities];
    UIColor *color = Color(spec[@"color"] ?: a[@"value_color"], [HATheme primaryTextColor]);
    UILabel *label = [self label:@"" frame:frame size:size color:color align:NSTextAlignmentCenter];
    NSMutableAttributedString *value = [[NSMutableAttributedString alloc] initWithString:number attributes:@{NSFontAttributeName: [UIFont systemFontOfSize:size weight:UIFontWeightSemibold], NSForegroundColorAttributeName: color}];
    if (unit.length) [value appendAttributedString:[[NSAttributedString alloc] initWithString:[@" " stringByAppendingString:unit] attributes:@{NSFontAttributeName: [UIFont systemFontOfSize:unitSize weight:UIFontWeightMedium], NSForegroundColorAttributeName: color}]];
    label.attributedText = value;
    label.accessibilityLabel = value.string;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    CGSize size = self.contentView.bounds.size;
    if (!self.needsRebuild && CGSizeEqualToSize(size, self.previousSize)) return;
    self.previousSize = size;
    self.needsRebuild = NO;
    if ([self.table[@"vacuum_page"] boolValue]) {
        if (!self.vacuumView) {
            for (UIView *v in self.contentView.subviews) [v removeFromSuperview];
            self.panelView=nil;
            self.vacuumView=[[HAIPadVacuumView alloc] initWithFrame:self.contentView.bounds];
            [self.contentView addSubview:self.vacuumView];
        }
        self.vacuumView.frame=self.contentView.bounds;
        [self.vacuumView update:self.table];
        return;
    }
    if (self.vacuumView) {[self.vacuumView setPageVisible:NO];[self.vacuumView removeFromSuperview];self.vacuumView=nil;}
    if ([self.table[@"panel"] boolValue]) {
        if (!self.panelView) {
            for (UIView *v in self.contentView.subviews) [v removeFromSuperview];
            self.panelView = [[HAIPadPanelView alloc] initWithFrame:self.contentView.bounds];
            [self.contentView addSubview:self.panelView];
        }
        self.panelView.frame = self.contentView.bounds;
        [self.panelView update:self.table entities:self.entities];
        return;
    }
    self.panelView = nil;
    for (UIView *v in self.contentView.subviews) [v removeFromSuperview];
    NSDictionary *t = self.table, *a = t[@"appearance"];
    NSArray *rows = t[@"rows"], *headers = t[@"headers"];
    if (!headers.count || !rows.count) return;
    CGFloat width = self.contentView.bounds.size.width;
    CGFloat pad = 10, y = 8;
    if (width <= 30) return;
    UIColor *muted = [HATheme secondaryTextColor];
    if ([t[@"title"] length]) {
        [self label:t[@"title"] frame:CGRectMake(pad,y,width-2*pad,24) size:HAIPadTableClampedSize(a, @"title_font_size", 11, 24) color:[HATheme primaryTextColor] align:NSTextAlignmentLeft];
        y += 28;
    }
    CGFloat iconSize = HAIPadTableClampedSize(a, @"icon_size", 16, 48);
    BOOL names = [a[@"show_resource_names"] boolValue];
    CGFloat leading = MIN(width * .29, names ? 120 : MAX(52, iconSize + 12));
    CGFloat column = (width - 2*pad - leading) / headers.count;
    if (column < 12) return;
    for (NSUInteger i=0; i<headers.count; i++) [self label:headers[i] frame:CGRectMake(pad+leading+i*column+3,y,column-6,28) size:HAIPadTableClampedSize(a, @"header_font_size", 10, 24) color:muted align:NSTextAlignmentCenter];
    y += 30;
    CGFloat dividerStart = y - 28;
    CGFloat valueSize = HAIPadTableClampedSize(a, @"value_font_size", 12, 48);
    CGFloat unitSize = HAIPadTableClampedSize(a, @"unit_font_size", 7, valueSize);
    CGFloat costSize = [a[@"cost_font_size"] doubleValue] > 0 ? HAIPadTableClampedSize(a, @"cost_font_size", 9, 40) : valueSize*.75;
    CGFloat costUnitSize = [a[@"cost_unit_font_size"] doubleValue] > 0 ? HAIPadTableClampedSize(a, @"cost_unit_font_size", 7, costSize) : unitSize*.75;
    for (NSDictionary *row in rows) {
        CGFloat h = RowHeight(row, a);
        if ([a[@"horizontal_dividers"] boolValue]) [self line:CGRectMake(pad,y,width-2*pad,1)];
        BOOL showName = names || [row[@"always_name"] boolValue];
        NSString *glyph = [row[@"icon"] length] ? [HAIconMapper glyphForIconName:row[@"icon"]] : nil;
        if (glyph.length && [row[@"icon"] length]) {
            CGFloat ih = showName ? MIN(iconSize, h-25) : MIN(iconSize,h-8);
            UILabel *icon = [self label:glyph frame:CGRectMake(pad,y+(showName ? 4 : (h-ih)/2),leading,ih) size:ih color:Color(row[@"icon_color"], muted) align:NSTextAlignmentCenter];
            icon.font = [HAIconMapper mdiFontOfSize:ih];
        }
        if (showName) [self label:row[@"name"] frame:CGRectMake(pad,y+(glyph.length && [row[@"icon"] length] ? h-22 : (h-22)/2),leading,22) size:HAIPadTableClampedSize(a, @"resource_name_font_size", 9, 22) color:muted align:NSTextAlignmentCenter];
        NSArray *cells = row[@"cells"];
        for (NSUInteger i=0;i<headers.count && i<cells.count;i++) {
            NSDictionary *c = cells[i]; BOOL secondary = [c[@"secondary"] count] > 0;
            CGFloat x = pad+leading+i*column+4;
            if (secondary) {
                CGFloat top = y+5, mainH = h*.54;
                [self value:c[@"value"] frame:CGRectMake(x,top,column-8,mainH) size:valueSize unitSize:unitSize appearance:a];
                [self value:c[@"secondary"] frame:CGRectMake(x,top+mainH,column-8,h-mainH-9) size:costSize unitSize:costUnitSize appearance:a];
            } else {
                [self value:c[@"value"] frame:CGRectMake(x,y+3,column-8,h-6) size:valueSize unitSize:unitSize appearance:a];
            }
        }

        if(row[@"history_entity"]){
            __weak UIView *anchor=self.contentView;
            HAPanelButton *tap=PButton(self.contentView,@"",CGRectMake(0,y,width,h),muted,YES,^{
                [HAIPadDetails showMonthlyFrom:anchor title:[NSString stringWithFormat:@"%@ · по месяцам",row[@"name"]] entityId:row[@"history_entity"] unit:row[@"history_unit"] color:Color(row[@"icon_color"],muted) tariff:[row[@"history_tariff"] isKindOfClass:[NSNumber class]]?row[@"history_tariff"]:nil costColor:Color(row[@"history_cost_color"],PGreen()) months:[row[@"history_months"] integerValue] timeZone:[NSTimeZone timeZoneWithName:@"Europe/Moscow"] appearance:PDict(row[@"history_appearance"])];
            });
            tap.backgroundColor=[UIColor clearColor];tap.accessibilityLabel=row[@"name"];
        }
        y+=h;
    }
    if ([a[@"vertical_dividers"] boolValue]) for (NSUInteger i=0;i<headers.count;i++) [self line:CGRectMake(pad+leading+i*column,dividerStart,1,y-dividerStart)];
}
@end
